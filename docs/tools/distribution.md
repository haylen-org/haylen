# 🚚 Distributing apps

This guide is for app developers who create, run and ship apps. A Haylen app is a folder with `haylen.json`, its code and its assets. The same app builds for every platform through one pipeline: the tooling resolves the app for a target, a backend generates the native project of that target in the build folder, the native tools of the platform build it against a prebuilt engine SDK, and the tooling verifies the result before it launches or packages it. The app never holds a platform project, and no app build compiles the engine.

The guide covers the targets and their backends, the pipeline, the generated projects of each platform and what an app customizes in them, signing, release builds, packages, store packs, native libraries, the engine SDK of each platform, splash screens, development mode, the web loader and the platforms that Haylen supports. The [command reference](../reference/commands.md) lists every command with its options and its result, the [plugin guide](../platform/plugins.md) covers plugins, and the [build guide](build.md) covers how the engine SDKs are built.

## Quick start

```sh
haylen sdk build --target player
haylen app new ~/apps/my-game --name "My Game" --identifier com.example.mygame
haylen app run ~/apps/my-game
haylen sdk build --target ios-simulator
haylen app run ~/apps/my-game --target ios-simulator
```

The command `app new` writes the starter app. The command `sdk build` builds the engine SDK of a target once, which every app of the machine then shares. The commands that build an app also build a missing SDK themselves, so `sdk build` only builds it ahead of time. The command `app run` prepares, builds, verifies and launches the app: without `--target` a Lua app plays in the desktop player of this machine in development mode, which reloads edited scripts and assets, and with `--target` it builds for that platform and launches the app on a simulator, an emulator, a device, this computer or a local web server.

An app written in C++ starts the same way, with `--kind cpp`, and goes through the same backends:

```sh
haylen app new ~/apps/my-cpp-game --kind cpp
haylen sdk build --target android
haylen app run ~/apps/my-cpp-game --target android
```

A new app draws in 2D and leaves the plugins of 3D out through `"engine": {"remove": ["haylen.gltf", "haylen.navigation3d"]}` in its `haylen.json`, which makes a Release app for Android about 23.5 MB smaller and its download about 9.2 MB smaller. An app that starts with `--dimension 3d` keeps them, and the build of an app that carries 3D and uses nothing of it says once what it weighs and which lines leave it out.

## Targets

A target is a name that the commands take with `--target`. Each target belongs to one backend, which declares it with its system, the place where the app runs, its architectures with their binary interfaces, its toolchain and the kinds of app it builds. The command `haylen doctor` lists every target with its backend, its engine port, its SDK and the tools this machine has and lacks for it.

| Target | Backend | Runs on | Kinds | Builds on |
| --- | --- | --- | --- | --- |
| `player` | `player` | The desktop player of this machine, in development. | Lua | macOS, Windows, Linux |
| `macos` | `apple` | This Mac and other Macs. | Lua, C++ | macOS |
| `catalyst` | `apple` | The iPad app as a Mac app, through Mac Catalyst. | Lua, C++ | macOS |
| `ios`, `ios-simulator` | `apple` | iPhone and iPad, or their simulators. | Lua, C++ | macOS |
| `tvos`, `tvos-simulator` | `apple` | Apple TV, or its simulator. | Lua, C++ | macOS |
| `visionos`, `visionos-simulator` | `apple` | Apple Vision Pro, or its simulator. | Lua, C++ | macOS |
| `android` | `android` | Phones, tablets and Android TV, from one APK, and the watches of Wear OS and the cars of Android Automotive OS in builds of their own. | Lua, C++ | macOS, Windows, Linux |
| `web` | `web` | Browsers, through WebGPU or WebGL2. | Lua, C++ | macOS, Windows, Linux |
| `windows` | `desktop` | Windows. | Lua, C++ | Windows |
| `linux` | `desktop` | Linux. | Lua, C++ | Linux |
| `server` | `server` | This machine, as a [dedicated server](../network/dedicated-server.md) without a window, a GPU or an audio device, and a container image of a Linux server. | Lua, C++ | macOS, Windows and Linux for development, Linux for a release |

Without `--target`, a command takes the default target of the kind of the app on this machine: `player` for a Lua app on every desktop, and for a C++ app `macos` on a Mac, `windows` on Windows and `linux` on Linux. The `player` target compiles nothing and has no Release configuration, since the release of an app is built for the target of each platform.

Each target builds its default architectures, the one of this Mac for what runs on it or on its simulators, `arm64` for Apple devices, the one of this machine for Windows and Linux, `x86_64` or `arm64`, and `arm64-v8a`, `armeabi-v7a` and `x86_64` together for Android. The option `--architecture` names others, and it repeats. The commands `app run`, `app test` and `app check` build only for the device that the app plays on, such as the ABI of a connected Android device, as a debug build for one device does on Android, unless `--architecture` names the architectures, while `app build` and `app package` keep every architecture that the target ships. Every architecture of a request is resolved on its own, with its own SDK slice, and the backend joins them into one product, such as one APK with every ABI.

A backend and an engine port are separate extensions of the tooling, which register through the entry point groups `haylen.backends` and `haylen.engine_ports`. The registry matches a target with the port that builds its engine by their system, environment, toolchain, binary interfaces and capabilities, never by their names, as the [build guide](build.md) explains. The core of the tooling names no platform, so a new platform is a backend and an engine port that someone installs, without a change to the commands.

## The pipeline

Every app, Lua or C++, goes through the same steps on every target:

1. **Resolve.** The tooling reads `haylen.json`, picks the target, resolves the plugins for its platform in load order, merges their contributions with the settings of the app, settles the oldest system version, chooses the SDK slice of every architecture and freezes the result. Every error of this step names the manifest or the plugin it comes from.
2. **Prepare.** The backend generates the native project from the resolved product, writing only the files that changed.
3. **Build.** The native tools of the platform build the project: Xcode on Apple platforms, Gradle with its external CMake build on Android, CMake on Windows and Linux, and Emscripten with CMake on the web. The engine always comes from the SDK.
4. **Verify.** A generic check proves that the product exists and has a component for every target, and the backend adds what only its platform knows, such as architectures, frameworks, manifest entries, the needs of every plugin and, in a release, what a release never ships.
5. **Run.** The backend launches the app, in development with the Debug configuration.

The commands `app prepare`, `app build`, `app verify` and `app run` stop after the step they name, and `app run` says each step as it goes. The command `project inspect` shows the result of the first step: every value with its origin and the reason it has it, the plugins with their parameters, the merged contributions with their owners and the SDK slice of every architecture. The [command reference](../reference/commands.md) lists their options.

```sh
haylen project inspect ~/apps/my-game --target android
haylen app prepare ~/apps/my-game --target ios-simulator
haylen app build ~/apps/my-game --target web --config Release
haylen app verify ~/apps/my-game --target web --config Release
```

The option `--config` picks the configuration of the app: `Debug` ships the package as it is, and `Release` ships the protected release with the bootstrap of the app, as [release builds](#release-builds) explain. The option `--engine-config` picks the configuration of the engine SDK, `Release` by default, and `Debug` only to debug the engine itself, because it runs many times slower. Before the preparation, the shaders of the app whose sources changed compile again into the import cache of the app, as [compiling shaders](../graphics/shaders.md#compiling) describes.

The build of an app never compiles the engine, which always comes from an installed SDK. When no installed SDK of the current engine sources holds an architecture of the target in the configuration of the engine, because none was built or it was built from other sources or in another configuration, the commands that prepare or build the app first build that SDK through the engine port, as `haylen sdk build` does, in a step of its own that says so and how long a first build takes. The commands `project inspect` and `app verify` never build, and they stop with the `haylen sdk build` command that makes the SDK. An SDK of the current sources that serves no app of the target, such as one that runs only on newer systems than the app, stops every command with the reason.

## C++ apps and Lua

A Lua app runs its Lua modules in the Lua player, which links the Lua layer of the engine. A C++ app runs the application of its own sources, and the key `lua` of its `cpp` section decides whether it runs Lua too. The key is `false` by default, so a C++ app links nothing of Lua unless it asks for it:

```json
{
    "kind": "cpp",
    "cpp": {"sources": ["src"], "lua": true}
}
```

| Part | A C++ app without Lua | A C++ app with `cpp.lua` |
| --- | --- | --- |
| The Lua layer | Not linked, so the binary holds no Lua, no Lua module of Varn, no module reload and no Lua debugger. | Linked as `haylen::lua`, or `HaylenLua.xcframework` on Apple platforms, and its application runs Lua through a `haylen::lua::Application`. |
| The package | `haylen.json`, `content/` and the `plugin.json` of every plugin. A `source/` folder in the app stays out of the package, and every command warns once that its Lua files do not run and that `cpp.lua` set to `true` runs them. | Also `source/` and the Lua modules of every plugin, as in a Lua app. |
| Hot reload in development | The files of `content/`, `haylen.json` and the shaders, which the engine reloads in place. | Also the Lua modules, which reload in place with the state of the app. |
| The developer tools | The developer console with the commands of the engine and of the app, the statistics, the inspector of the UI, the debug drawings and GPU captures. | The same, with the Lua debugger on the port of `--debugger-port`. |

The plugins of a C++ app without Lua work through their native parts and the [platform bridge](../platform/platform-bridge.md), which the C++ code calls, while their Lua APIs need an app that runs Lua. The [embedding guide](embedding.md#an-app-written-in-c) shows the application of a C++ app.

## Platform projects

The project of a platform is generated, deterministic and disposable. The developer never edits it, and nothing of it lives in the app folder. Each product of an app has a folder of its own under `build/apps/<app>-<hash>/<product>/`, where `<app>` is the name of the app folder, `<hash>` the start of the SHA-256 hash of its absolute path, so apps in folders with the same name never share builds, and `<product>` the target, the [build profile](#build-profiles) and the configuration, such as `ios-simulator-debug` or `windows-steam-release`, with the architectures added when a request names others than the default ones. A Debug run of `haylen app run` whose native parts change builds them in a second folder, the name of the first one followed by `-spare`, while the app of the first folder runs, and takes the two folders in turn from then on.

| Folder | What it holds |
| --- | --- |
| `project/` | The generated project, with `haylen-preparation.json`, the record of the preparation. |
| `build/` | The trees and caches of the native tools, such as the derived data of Xcode, the outputs of Gradle and the CMake trees. |
| `products/` | What the build made, such as the installed desktop app, the site of the web or the APK. |
| `package/` | The staged copy of the package, with every plugin at `plugins/<id>/`, for the targets that play it as it is. |

The record of the preparation names the version of the tooling, the backend and its version, the digest of its template, the SDK, the build profile and the digest of every input: the resolved product, the files of the package, the folders of the plugins, the C++ sources of the app and the files that the sections of `platforms` name. A preparation whose record matches writes nothing, and a preparation of the same inputs writes the same files, so deleting `project/` and preparing again gives the same project. A Release preparation builds the protected release again every time, since the keys of the app are no input of the record.

### What an app customizes

Everything that an app changes in a generated project is a key of the `platforms` section of `haylen.json`, or a file of the app repository that such a key names. Each section belongs to the backend that declares it, and a section that no installed backend reads stops the resolution with the list of the sections there are.

```json
{
    "platforms": {
        "apple": {"team": "ABCDE12345", "privacy": {"NSPrivacyTracking": false}},
        "ios": {"devices": ["iphone"], "infoPlist": {"NSCameraUsageDescription": "The camera scans the cards of the game."}, "minimumSystemVersion": "17.0"},
        "android": {"manifest": {"removedPermissions": ["android.permission.VIBRATE"]}},
        "web": {"files": {"loader.css": "native/web/loader.css"}},
        "windows": {"files": {"resources/app.ico": "art/app.ico"}}
    }
}
```

A setting that the app leaves out takes the default of its backend, such as both devices of `platforms.ios.devices`, and the command `haylen project inspect` shows every setting of the target with its value and whether it comes from `haylen.json` or from that default.

The [reference of `haylen.json`](../reference/haylen-json.md#platforms) lists the sections of every backend with their keys, and the keys that every section takes.

### Scripts after the preparation

The key `afterPrepare` of a section of `platforms` names a Python script of the app folder, such as `native/after-prepare.py`, which changes the generated project in what no key of `haylen.json` reaches, such as a build phase of Xcode or a line of a Gradle script. The tooling runs it with its own Python after every preparation that writes the project, once the backend wrote every file and before the native tools read them, such as XcodeGen on Apple platforms. It runs from the app folder with the folder of the project as its argument and these variables in its environment:

| Variable | Value |
| --- | --- |
| `HAYLEN_PROJECT` | The folder of the generated project. |
| `HAYLEN_TARGET` | The target, such as `ios-simulator`. |
| `HAYLEN_PLATFORM` | The platform of the target, such as `ios`. |
| `HAYLEN_APP` | The app folder. |

```python
import os
import sys
from pathlib import Path

project = Path(sys.argv[1])
script = project / "app" / "build.gradle.kts"
script.write_text(script.read_text() + "\nandroid.lint.abortOnError = false\n")
print("Changed the project of", os.environ["HAYLEN_TARGET"])
```

The script runs the same way in the Debug and the Release configurations, so both declare the same. Its content joins the inputs of the preparation, the files it writes join the project, and a preparation of the same inputs keeps the project as the script left it, so the project stays the same for the same inputs. The scripts of the sections that apply to a target run in the order of the sections, such as `apple` and then `ios`. A script that fails stops the preparation with a sentence that names the script and the target, and its output shows why. The command `haylen project inspect` lists each script with the key it comes from.

### How values merge

Each value of a generated project has one owner, and the resolution decides them in a fixed order instead of the order in which it read the files:

- The app defines its identity and the settings that its sections allow. The name, the identifier, the version, the build number, the category and the orientation come from `haylen.json` alone.
- Plugins declare what they need, as typed contributions of their `plugin.json`, as the [plugin guide](../platform/plugins.md) describes.
- The SDK and the engine port declare constraints that no setting of the app cancels, such as the oldest system that the engine runs on, the architectures of each slice and the graphics APIs a slice holds.
- The backend translates the result into the project of its platform.

Values that belong to one owner are validated, and values that several owners give merge by the rule of their type. The keys `infoPlist`, `entitlements` and `privacy` of the app are contributions of the app, which merge with those of the plugins: objects join key by key, lists gain the items they lack, so two ad plugins share `SKAdNetworkItems`, and two owners that give one key different values stop the resolution with both named. Contributions that accumulate, such as the frameworks, the Maven repositories or the URL schemes, join by their identity, and two that share an identity with different values stop it too. No value silently replaces another.

The oldest system version follows the same order. A version that the app sets is final, and a plugin that needs a newer one stops the resolution with both versions, instead of moving the audience of the app. Without a version of the app, the newest version that a plugin needs counts. The SDK slice must run on that version, and when the app names none the slice gives it.

The command `project inspect` shows every merged value with its owners and origins, and the minimum system version with where it comes from and why.

## Running an app

```sh
haylen app run ~/apps/my-game
haylen app run ~/apps/my-game --target macos
haylen app run ~/apps/my-game --target ios-simulator --device "iPhone 17e"
haylen app run ~/apps/my-game --target android --device emulator-5554
haylen app run ~/apps/my-game --target web --open
haylen app run ~/apps/my-game --target linux --config Release
```

The command `app run` builds and verifies the app as `app build` does, stops when the verification fails, and then hands the app to its backend, which launches it:

| Target | Launch |
| --- | --- |
| `player` | Starts the desktop player of the SDK of this machine with the staged package and the folder of the native libraries of the app. |
| `server` | Starts the installed server of the app on this machine, which plays the app at a fixed tick rate and logs to the terminal of the run. |
| `macos` | Starts the executable of the app bundle, whose log goes to its standard output. |
| `catalyst` | Starts the executable of the Mac Catalyst bundle and streams its log from the unified log. |
| `ios-simulator`, `tvos-simulator`, `visionos-simulator` | Boots the simulator that `--device` names without a window, or else a booted one, or else the first one of the family, installs the app with `xcrun simctl install` and launches it with `launch --console-pty`, while the log of the app streams from the unified log of the simulator. An iOS simulator that the run boots takes the app once its notification center loaded its apps, as [the UI tests](testing.md#apple-platforms) describe. A simulator that the run booted shuts down when it ends. |
| `ios`, `tvos`, `visionos` | Installs the app with `xcrun devicectl device install app` on the device that `--device` names, and launches it with `device process launch --console` and the variable `OS_ACTIVITY_DT_MODE`, which makes the process mirror its unified log to its error output. The run shows the records of the engine from that output and leaves out those of the system, such as the ones of UIKit. |
| `android` | Installs the APK, or the bundle of a release whose asset packs Google Play delivers after the install, on the device or emulator that `--device` names, or on the only one connected, starts it with its launcher intent and streams the log of its process. |
| `web` | Serves the site on `--host` and `--port` with the headers of its `headers.json`, and opens it with `--open`. |
| `windows`, `linux` | Registers the URL schemes of the app for the installed app of the products folder, then runs its executable. |

The command `haylen devices` lists the identifiers that `--device` takes. Where the log of the engine goes:

- On desktops, to the standard output.
- On Android, to the log of the process, with `haylen` as the tag. The run streams it with `adb logcat`, filtered to every line of the engine, printed as on a desktop, to the lines of the plugins of the app, which log under their id as the tag, and to the crashes of its Java code under `AndroidRuntime`. The rest of the process, such as the warnings of the graphics driver, stays out, and `adb logcat` still shows it.
- On iOS, tvOS, visionOS and Mac Catalyst, to the unified log, with the bundle identifier of the app as the subsystem and `haylen` as the category. A device gives the Mac no stream of its unified log, so the run of a device shows the records that the process mirrors to its error output, and Console.app shows the whole log of the device.

#### While the app runs

Once the app runs, `app run` prints a summary of the app, the device and the configuration under the title `Running`, in development also how saved files reach the app and the port of `--debugger-port` that an editor attaches its [debugger](debugger.md) to, and the keys that act on the app under the title `Keys`, one per line. The log of the app follows.

```text
==> Preparing the project of "My Game" for "ios-simulator" in the "Debug" configuration
==> Building "My Game" for "ios-simulator"
==> Launching "My Game" on "ios-simulator"

Running
  App            My Game ("com.example.mygame")
  Device         iPhone 17e, simulator
  Configuration  "Debug", with the engine in "Release"
  Hot reload     Every file saved in the app reloads in it
  Debugger       Attach an editor to port 4711 of this machine

Keys  11
  r  Reload what changed
  R  Restart the app
  d  Open the developer console, which runs commands in the app
  s  Show the statistics of the app, compact, full or off in turn
  i  Show or hide the inspector of the app
  p  Turn the debug drawings of the app on or off
  g  Capture a frame of the GPU
  n  Simulate the next network, Wi-Fi, mobile, poor or none
  c  Clear the screen
  q  Quit
  h  List the keys
```

| Key | What it does |
| --- | --- |
| `r` | Sends the files saved since the last batch at once, for a save that the development server has not seen yet. |
| `R` | Restarts every connected app from its package with a fresh Lua state, which the app reports back. |
| `d` | Opens the [developer console](../lua-api/debug.md#console), as the next section describes. |
| `s` | Moves the [statistics](../lua-api/debug.md#statistics) of every connected app to the next mode: the compact numbers in a corner, then the statistics window, then nothing. It runs the console command `stats`. |
| `i` | Shows or hides the [inspector](../lua-api/debug.md#inspector) of every connected app, a window that lists and edits the values of its scenes, its autoloads, its watched values, its globals and its selection, and that picks a sprite or a node on the screen and moves, turns and scales it with handles, as [picking on the screen](../lua-api/debug.md#picking-on-the-screen) describes. It runs the console command `inspector`. |
| `p` | Turns the [debug drawings](../lua-api/debug.md#drawings) of every connected app on or off, such as the shapes of physics and the bounds of sprites. It runs the console command `draw`. |
| `g` | Asks every connected app for a capture of its next frame with the capture tool of its graphics API, through the console command `gpuCapture`, and the terminal prints the path of each capture file once the app wrote it, as [GPU captures](../lua-api/debug.md#gpu-captures) describes. The command `app capture` does the same from another terminal. |
| `n` | Moves every connected app to the next [simulated network](developer-tools.md#simulating-a-bad-network), Wi-Fi, mobile, poor and then none, for a match that must hold on a bad connection. It runs the console command `network next`. |
| `c` | Clears the screen and its scrollback. |
| `q` | Quits the app and ends the command: it terminates the app on a simulator or on Android, stops the server of a web page and ends the process of the app elsewhere. |
| `h` | Lists the keys again. |

A key acts at once, without Enter, in an interactive terminal. The keys `r`, `R`, `d`, `s`, `i`, `p`, `g` and `n` need the development server, so the Release configuration offers only `c`, `q` and `h`. They reach the app wherever it runs, so a phone, a TV or a browser shows its statistics, its inspector and its drawings and captures its GPU frames without a keyboard. The terminal prints the answer of each app, such as `The statistics are "compact".`. Without an interactive terminal, such as in continuous integration, the summary still prints and no key is read, so a run whose output goes to a file streams the log of the app there too. A signal that ends the command, `SIGTERM`, `SIGHUP` or `SIGALRM`, such as the one of a bound on its time, stops the app as the key `q` does before the command ends, so no app runs on without its log.

##### The developer console

The key `d` opens the developer console of the running app in the terminal. A line with the prompt `>` stays at the bottom of the terminal, and the log of the app prints above it, so the two never mix. The console takes every key until Escape, or Enter on an empty line, gives the keys back to the run. While the line is empty, a dim hint on it says how to list the commands and how to leave.

```text
The console runs each line in the app. Type "help" to list the commands. Tab completes, the arrows go through the lines typed before, and Escape or Enter on an empty line goes back to the keys.
> timeScale 0.25
The time scale is 0.25.
>
```

| Key | What it does in the console |
| --- | --- |
| Enter | Runs the line in every connected app. The answer of each app prints above the line, broken between words at the width of the terminal, and an error prints after `Error:`. On an empty line it closes the console and gives the keys back to the run. |
| Tab | Completes the word before the cursor: the name of a command, or `true` and `false` for a boolean argument. When several commands start the same way, it completes what they share and lists them. |
| Up and Down | Go through the lines typed before in this run. |
| Left, Right, Home and End | Move the cursor. Ctrl+A and Ctrl+E also go to the start and the end. |
| Backspace and Delete | Remove the character before or after the cursor. Ctrl+U removes the whole line. |
| Escape | Closes the console and gives the keys back to the run. |

Type `help` to list the commands of the app, with how to type each one in a column and what it does beside it, broken between words at the width of the terminal and aligned under the column, and `help stats` to show one command. The terminal answers `help` itself from the commands that the app sent, so the list prints once however many apps are connected. The [console reference](../lua-api/debug.md#console) lists the commands of the engine, such as `timeScale 0.25`, `pause`, `restart`, `inspect watched.player` and `lua player.speed`, and shows how an app adds its own, such as `gold 50`. The console asks the app for its commands as it opens and after every line, so the completions follow the commands that the app adds and removes as it runs.

## Name

The `name` of `haylen.json` is the name that people read: the title of the window, the label of the launcher, the display name of the bundle and the entries of the menus. It is optional. An app without a `name`, or with an empty or `null` one, is `Haylen App` in the engine and in every generated project alike. The one-word names of an app, such as the executable of a desktop and its packages, come from the app folder in lowercase dash-case, and a folder name without letters or digits gives `haylen-app`.

## Identifier

The `identifier` of `haylen.json` is the reverse domain identifier of the app, such as `com.example.skygarden`. It is the bundle identifier on Apple platforms, the application id on Android, the name of the desktop entry on Linux and the folder where the engine keeps the storage of the app. On Android it is also the Java package of the app, so the preparation for Android refuses an identifier with a word that Java reserves, such as `com.example.new`, which the other platforms take. It is optional while the app runs on this machine. An app without it takes an identifier that the tooling generates for its folder: `local.`, the ASCII letters and digits of the folder name in lowercase, without the digits it starts with, and eight hexadecimal digits of the BLAKE2b hash of the resolved path of the folder, such as `local.skygarden3fa9c1d2`. The domain `local` belongs to no one, and the hash keeps two app folders from ever sharing an identifier, so two apps never replace each other on a device or share their storage. The engine follows the same rule for every package without an identifier, by the location the package comes from, so no two apps share an identifier or their storage however they run:

| Package | Location |
| --- | --- |
| A folder or a zip file that the player runs directly, such as with `haylen --dev <folder>` | The resolved path of the folder or the file, so a folder has one identifier in the player and in the tooling. |
| A package that [`haylen.launch`](../lua-api/haylen.md#haylenlaunchpath-options) plays with an `address` | The address that the launcher downloaded it from, such as `https://example.com/apps/sky-garden.zip`, whose last part, without its query and fragment, names it. Without an `address`, the resolved path of the file. |
| A package that a web page downloads from its [`packageUrl`](build.md#page-setup) | The address of the package. On a page with a `storageNamespace`, the location of a project of a web editor. |
| A package whose bytes a web page hands over, or a project of a [web editor](build.md#the-editor-contract) | The origin of the page and the `storageNamespace` of the project, such as `https://editor.example.com/project-42`, so the identifier and the database of its user data belong to the same project. |
| Any other package in memory | The location that its creator names. |

An address counts whole, with its query, since `download?app=garden` and `download?app=harbor` are two apps. So an address whose query changes with every visit, such as a signed one or one that names a version, names a new app each time, and the player loses what they saved. Give such an app an `identifier` in its `haylen.json`, or give the page that plays it a [`storageNamespace`](build.md#page-setup). The sentences that people read, on the error screen, in the log and in what a page reports, show the address without its user, its query and its fragment, where a download address often carries a signed token.

The bundle of a built app always carries the identifier that the tooling writes, so a bundle without one is damaged and stops the app with a sentence that says to build it again with `haylen app build`. The screen of an app that did not load belongs to no app, so it has no identifier and keeps no files. The tooling and the engine tests check both sides against the same cases of `engine/tests/data/app-identifiers.json`.

The generated identifier is a valid bundle identifier and Android application id. The package of the app carries it in a copy of `haylen.json` in the build folder of the app, with the identifier as its first key and every other line in its place, so the engine, the storage and every local target take it: this Mac, the desktops, the simulators, the emulator and the browser. The tooling never writes into the app folder, and the command `haylen project inspect` shows the identifier with `identifierGenerated`.

The steps that need an identifier of the developer stop an app without one with a sentence that says to add `identifier` to `haylen.json`:

- Signing an app for a device of iOS, tvOS or visionOS, since Apple registers the identifier for the team that signs it.
- Every Release build, every package and every command of `haylen content` that reads the keys, since the content keys of an app are kept per identifier, so no two apps share them.

## Version and build number

Every platform takes two numbers from `haylen.json`. The `version`, such as `1.2.0`, is the version that people see in the stores, and it is `1.0.0` when `haylen.json` gives none, as the engine reads it too. The `build` is a whole number that grows with every upload of the app, such as 1, 2 and 3, and it starts at 1 when `haylen.json` gives none. The `build` is the only source of every build number of the app, so nothing derives one from the version, and no setting of a section sets one of its own.

| Platform | `version` | `build` |
| --- | --- | --- |
| Apple | `MARKETING_VERSION`, which is `CFBundleShortVersionString`. | `CURRENT_PROJECT_VERSION`, which is `CFBundleVersion`. |
| Android | `versionName`. | `versionCode`. |
| Windows | The first three numbers of the version resource and its texts. | The fourth number of the version resource. |
| Linux | The version of the `.deb` package and the AppImage. | Nothing, since the desktop entry and the metainfo carry no build number. |
| Protected releases | Nothing. | The app build of the release and of the content that `content publish` publishes. |

Google Play refuses an upload whose `versionCode` is not higher than the last one, and takes at most 2100000000, so the `build` is a number from 1 to 2100000000. It takes each `versionCode` of an application id once, and the builds for watches and cars share the id of the app, so they count in [ranges of their own](#watches-and-cars). The App Store refuses a build number that it already received for the same version. A content channel serves the build that published it and every later build, as the [content guide](../content/content.md#publication-trees) explains. So raise the `build` before every upload, and keep the `version` for what people see.

```json
{
    "name": "Sky Garden",
    "identifier": "com.example.skygarden",
    "version": "1.2.0",
    "build": 14,
    "category": "game"
}
```

Continuous integration gives its own number through a [variable of the environment](../reference/haylen-json.md#values-of-the-environment), such as `"build": "$ENV{BUILD_NUMBER}"`, so no job writes into `haylen.json`. The `version` and the `identifier` take one too. A build without the variable stops and names it.

## Category

An app can name its `category` in `haylen.json`, such as `"game"` or `"utility"`. The stores and the app menus of the systems show the app among the apps of its kind. The key is optional and has no default, since only the app knows what it is and a default would label it wrong. An app without it prepares, builds and runs on every target, and every generated project leaves the category out. The command `haylen app new` writes the category only when `--category` names one.

```json
{
    "name": "Star Atlas",
    "identifier": "com.example.staratlas",
    "version": "1.0.0",
    "category": "education"
}
```

Each backend maps the category to the one of its platform. On Linux the desktop entry lists one main category of the freedesktop menu, with an additional category where one fits, the AppStream metainfo lists the same, and the `.deb` package takes a section of the Debian archive. On macOS and Mac Catalyst the `Info.plist` takes `LSApplicationCategoryType`, which the Mac App Store and the Finder read. The key belongs to the engine with `haylen.json` as its origin, so an `infoPlist` of the app that gives it another value stops the preparation, as [how values merge](#how-values-merge) describes. On Android the `<application>` takes `android:appCategory` where Android has a matching value, and nothing where it has none, and an app that wants another value of Android sets it in `applicationAttributes` of `platforms.android.manifest`.

| `category` | Linux desktop entry and metainfo | Debian section | macOS and Mac Catalyst | Android |
| --- | --- | --- | --- | --- |
| `game` | `Game` | `games` | `public.app-category.games` | `game` |
| `entertainment` | `AudioVideo` | `misc` | `public.app-category.entertainment` | None |
| `education` | `Education` | `education` | `public.app-category.education` | None |
| `productivity` | `Office` | `misc` | `public.app-category.productivity` | `productivity` |
| `utility` | `Utility` | `utils` | `public.app-category.utilities` | None |
| `graphics` | `Graphics` | `graphics` | `public.app-category.graphics-design` | `image` |
| `music` | `AudioVideo` and `Audio` | `sound` | `public.app-category.music` | `audio` |
| `video` | `AudioVideo` and `Video` | `video` | `public.app-category.video` | `video` |
| `social` | `Network` and `Chat` | `net` | `public.app-category.social-networking` | `social` |
| `developer` | `Development` | `devel` | `public.app-category.developer-tools` | None |

The other platforms take no category from the app. The `Info.plist` of iPhones, iPads, the Apple TV and the Vision Pro has none, since App Store Connect sets the category of those apps. The web app manifest of a site names none, the Inno Setup installer of Windows has no category, and Steam and Google Play take the category of an app in Steamworks and the Play Console.

An app without a category gets no `LSApplicationCategoryType`, no `android:appCategory`, no `Categories` in its desktop entry, which the desktop entry specification leaves optional, and no `categories` in its metainfo, so desktops list it with the apps of no category. Its `.deb` package takes the section `misc`, which Debian keeps for packages that fit no other section. The one package that needs a category is the AppImage of the Linux `installer` format, since the AppImage tool refuses a desktop entry without `Categories`, so `haylen app package --format installer` on Linux stops an app whose desktop entry lists none and says to add `category` to `haylen.json`. The Mac App Store also requires `LSApplicationCategoryType` in every app it receives, so an app for it names its category.

## The icon of the app

The key `icon` of `haylen.json` gives the app one picture, and every build draws the icons of its platform from it. The picture is a square of at least 1024 pixels on a side, a PNG, WebP or JPEG image, or an SVG document, which stays sharp at every size. Its path counts from the app folder, outside `content/`, so the picture never ships in the package:

```json
{
    "icon": "icon.svg"
}
```

Let the picture fill its whole square, without rounded corners and without a margin, since each platform gives it its own shape. An icon with layers looks better where a platform moves or colors them, so the key also takes an object:

```json
{
    "icon": {
        "image": "art/icon.png",
        "foreground": "art/icon-front.png",
        "background": "#07112F",
        "monochrome": "art/icon-shape.svg"
    }
}
```

| Key | Value |
| --- | --- |
| `image` | The whole icon. |
| `foreground` | The icon without its background, on a transparent square of the same size. |
| `background` | A color, or the path of a square picture. The background of the splash, or else the clear color of the app, when the key is missing. |
| `monochrome` | The silhouette that Android colors in the theme of the person, on a transparent square. The shape of `foreground` when the key is missing. |

| Platform | What the tooling draws |
| --- | --- |
| iOS, iPadOS, Mac Catalyst | One opaque picture of 1024 pixels, `image` over `background`, which the system cuts. |
| macOS | `image` with rounded corners on the grid of Apple, from 16 to 1024 pixels. |
| tvOS | `background` as the back layer and `foreground`, or else `image`, as the front one, for the home screen and the App Store, and the four top shelf pictures with `image` in their middle. |
| visionOS | The same two layers, with the front one inside the circle of the system. |
| Android | The adaptive icon of `background` and `foreground`, or else `image`, in the middle that every launcher shows, its monochrome layer when the app gives `foreground` or `monochrome`, and the banner of Android TV. The Wear OS app of a [companion](#companion-apps) shows the same icon. |
| Windows | `app.ico` of the executable and the installer, from 16 to 256 pixels, and the three logos of the MSIX package, with rounded corners. |
| Linux | The icons of the desktop entry from 16 to 512 pixels, with rounded corners, and the document itself as the scalable icon when `image` is an SVG document. |
| Web | The icon of the tab, `apple-touch-icon.png`, and the icons of the web app manifest, one of them maskable, with which a browser offers to install the site. |

The model tool `haylen-model` of the desktop SDK draws them. It averages the light of the picture instead of its stored numbers, so a small icon keeps the brightness and the edges of the large one. The pictures lie in `icons/` of the build folder of the app, and only a changed icon draws again.

A set that you draw by hand replaces the one of its platform. Name it in the `files` of the section of that platform, such as `"files": {"Assets.xcassets/app-icon.appiconset": "art/ios"}` in `platforms.ios` for an icon with a dark and a tinted variant, or `"files": {"resources/app.ico": "art/app.ico"}` in `platforms.windows`. A file that `files` names always wins over the drawn one.

An app without the key shows the icon of Haylen, and a Release build of such an app warns, as it does for an app that still shows the picture that `haylen app new` gave it.

## The Apple project

The Apple backend serves macOS, Mac Catalyst, iOS and iPadOS, tvOS and visionOS, on their devices and simulators, for Lua and C++ apps alike. It generates an XcodeGen spec with one app target, `App`, into `project/` of the product, and XcodeGen writes `App.xcodeproj` into `build/` of the product whenever the spec changed or the project is missing. Then `xcodebuild` builds the scheme `App` for the destination of the target, with its derived data in `build/derived/`.

| File in `project/` | Contents |
| --- | --- |
| `project.yml` | The spec of the app target and of a target per app extension. The app target links `Haylen.xcframework` of the Apple SDK, with `HaylenLua.xcframework` for a Lua app and a C++ app whose `cpp.lua` is `true`, and the system frameworks of the engine that the SDK lists for the platform. It compiles the Apple sources of the plugins, and for a C++ app the `cpp.sources` of `haylen.json`, which Xcode reads where they lie. It adds the frameworks, Swift packages, binary frameworks, resources, build scripts and app extensions of the plugins, and sets the deployment target to the oldest system version of the resolution. |
| `App.xcconfig` | The identity of the app: `HAYLEN_PRODUCT_NAME`, `HAYLEN_DISPLAY_NAME`, `HAYLEN_BUNDLE_IDENTIFIER`, `MARKETING_VERSION` and `CURRENT_PROJECT_VERSION`, which every target and the values of plugins name as `$(NAME)`. |
| `main.m` | Calls `haylen_main` once the classes of the plugins loaded, so the bridge handlers that they register as they load are in place. |
| `HaylenBridging.h` | Makes `HaylenPlugin.h`, which imports every header of the plugin API, visible to the Swift sources of the plugins. The module of the target is `HaylenApp`, so Objective-C reaches Swift classes through `HaylenApp-Swift.h`. |
| `Info.plist` | The `Info.plist` of the template, or of the app through `files`, joined with the keys of the engine and the `apple.infoPlist` contributions of the plugins and the app. |
| `App.entitlements` | The application groups of `storage.appGroups` of `haylen.json` in `com.apple.security.application-groups` and the `apple.entitlements` contributions of the plugins and the app, written when there are any. A Mac app without a team [leaves some out](#signing-on-this-mac). |
| `PrivacyInfo.xcprivacy` | The [privacy manifest](#privacy-manifest) of the app. |
| `Assets.xcassets` | The app icon of the template, or of the app through `files`. |
| `LaunchScreen.storyboard`, `Splash.xcassets` | On iOS, iPadOS, Mac Catalyst and tvOS, the launch screen and its image `splash-logo` and color `splash-background`, as [splash screens](#splash-screens) describe. |
| `app/` | The package, which the bundle carries as its resource `app`, or in the Release configuration the part of the protected release that ships with the app. |
| `HaylenBootstrap.cpp` | The bootstrap of the app. In the Release configuration the content tool writes it from the key folder of the app, with its sealed content keys. In the Debug configuration it holds only a check that stops a release build of the development package. |
| `swift/` | The [Swift helpers](../platform/plugins.md#swift-helpers) of the bridge, of plugin contexts and of screens, from the Apple SDK. |
| `HaylenAppNativeLibraries.cpp` | The list of the static [native libraries](#native-libraries) with the symbols that Lua reaches, which is empty when the app links none. |
| `HaylenAppPlugins.cpp` | The list of the [engine parts](#engine-parts) of the plugins and of the optional built-in plugins that the app keeps, which the app links in. |
| `extensions/<name>/` | The `Info.plist` and entitlements of each app extension of the plugins. |

The build settings of the app target come from the backend: C++20, the bridging header, the device families of the platform, the ad hoc signing of what runs on this Mac, the hardened runtime of macOS and the architectures of the product. The project compiles the Swift of the app and of the app extensions of the plugins in the Swift 6 language mode, as the [platform bridge guide](../platform/platform-bridge.md#swift) describes. The `buildSettings` of the `apple` section apply to every configuration and win over the settings of the backend, such as `CODE_SIGN_IDENTITY` for a manual signing or `SWIFT_VERSION`, the flags of `OTHER_CFLAGS` join the compile options of the SDK, such as `-ffp-contract=off`, which keeps the rounding of the engine in the C, C++ and Objective-C of the app, the flags of `OTHER_LDFLAGS` join the flags of the SDK and the native libraries, and the conditions of `SWIFT_ACTIVE_COMPILATION_CONDITIONS` join those of the immersive spaces of a visionOS app. A setting whose value another owner settles takes the value of that owner and stops the preparation with both owners named when it gives another one:

| Setting | Owner |
| --- | --- |
| `ARCHS`, `EXCLUDED_ARCHS`, `ONLY_ACTIVE_ARCH` | The architectures of the target or of `--architecture`, which the SDK slices of the build hold. |
| `SDKROOT`, `SUPPORTS_MACCATALYST` | The target. |
| `TARGETED_DEVICE_FAMILY` | [iOS devices](#ios-devices) on iPhones, iPads and Mac Catalyst, and the target elsewhere. |
| `IPHONEOS_DEPLOYMENT_TARGET`, `MACOSX_DEPLOYMENT_TARGET`, `TVOS_DEPLOYMENT_TARGET`, `XROS_DEPLOYMENT_TARGET` | The oldest system version of the target, which `minimumSystemVersion` or the SDK settles. |
| `PRODUCT_NAME`, `PRODUCT_BUNDLE_IDENTIFIER`, `MARKETING_VERSION`, `CURRENT_PROJECT_VERSION` | `name`, `identifier`, `version` and `build` of `haylen.json`. The bundle and the executable take a dash for each slash of the name, and the Home Screen shows the name as it is. |
| `DEVELOPMENT_TEAM` | `platforms.apple.team`, when it names one. |
| `INFOPLIST_FILE`, `GENERATE_INFOPLIST_FILE`, `CODE_SIGN_ENTITLEMENTS` | The `Info.plist` and the entitlements that join the template, the engine, the plugins and the app, which the app changes through `infoPlist`, `entitlements` and `files`. |
| `DEBUG_INFORMATION_FORMAT`, `DEPLOYMENT_POSTPROCESSING`, `LD_DETERMINISTIC_MODE`, `STRIP_INSTALLED_PRODUCT`, `STRIP_STYLE`, `SWIFT_SERIALIZE_DEBUGGING_OPTIONS`, `SWIFT_ENABLE_EXPLICIT_MODULES`, `CLANG_ENABLE_MODULE_DEBUGGING` | The Release configuration of every target, the app extensions and the watch app of the plugins included, whose apps ship without symbols, keep them in a dSYM for crash reports and name no folder of the machine, as [paths in objects](build.md#paths-in-objects) describes. The deterministic mode of the linker is off, since it gives the objects of two sources of one name the same time, and `dsymutil` then leaves the lines of both out of the dSYM. |

A visionOS app whose `xr.modes` names `immersiveVr` or `immersiveAr` compiles the [immersive space](../xr/visionos.md) of each of those modes from the class `HaylenImmersiveSpace` of the Swift helpers of the SDK, through the conditions `HAYLEN_XR_IMMERSIVE_VR` and `HAYLEN_XR_IMMERSIVE_AR` of `SWIFT_ACTIVE_COMPILATION_CONDITIONS`. Those spaces are scenes that visionOS 26 hosts in a UIKit app, so the preparation stops with a sentence that names `platforms.visionos.minimumSystemVersion` until the app sets it to `26.0` or newer.

Device builds sign the app, its App Clip, its watch app and its app extensions automatically with the development team of `platforms.apple.team`, or of the `DEVELOPMENT_TEAM` of `buildSettings`, or else with the team that the variable `HAYLEN_APPLE_TEAM` names, such as in continuous integration, and a device build without any stops with a sentence that names them. An app for this Mac signs as [Signing on this Mac](#signing-on-this-mac) describes.

An automatic signing needs a provisioning profile, an app identifier that Apple knows and a certificate. The key `platforms.apple.provisioning` says whether Xcode may make them:

| Value | What Xcode does |
| --- | --- |
| `update`, the default | It reaches the developer account of the team and creates or renews what the signing lacks: the profiles, the app identifiers, with the capabilities of the entitlements, and the certificates, of which an account holds only a few. The command says so before it starts Xcode. |
| `existing` | It signs with what this Mac has, as `xcodebuild` does by itself, and reaches no account. The command fails with the kind of the profile or the certificate that is missing. |

The variable `HAYLEN_APPLE_PROVISIONING` takes the same values for a machine, such as one of continuous integration or of a person whose role in the team may create nothing, and `existing` wins wherever one of the two says it. The choice counts for `haylen app build` and `haylen app run` of a device, for the formats `ipa` and `pkg` of `haylen app package`, and for `haylen app test` on a device or on Device Farm, which signs a runner with an app identifier of its own, `<identifier>.uitests.xctrunner`. No command asks a question about it. The default creates what is missing, so the first run on a phone needs no visit to the site of Apple, and it never does so without a line in the terminal.

The `Info.plist` of each platform in the template is complete. It holds `$(HAYLEN_DISPLAY_NAME)`, `$(MARKETING_VERSION)` and the other build settings for the values of `haylen.json`, and visible defaults such as `ITSAppUsesNonExemptEncryption`, the statement on export compliance that App Store Connect asks about, and `UIApplicationSupportsIndirectInputEvents`, through which UIKit hands the mouse and the trackpad of an iPad or a Mac to the app as a pointer. Those defaults are choices of the app, which the `apple.infoPlist` of the plugins and the app replace, such as `CFBundleDisplayName` for a shorter name on the Home Screen. The keys that the engine needs hold their values: the identity and the versions of `CFBundleExecutable`, `CFBundleIdentifier`, `CFBundleName`, `CFBundlePackageType`, `CFBundleShortVersionString`, `CFBundleVersion` and `CFBundleInfoDictionaryVersion`, the scene manifest, since the engine runs the app in scenes, which the scenes of the `apple.scene` contributions of plugins join, `UILaunchStoryboardName`, since the App Store requires a launch screen from iOS 27, `NSPrincipalClass` of macOS and `LSMinimumSystemVersion`, which `minimumSystemVersion` settles. A value that contradicts one of them stops the preparation with both owners. The keys of the engine join them:

- The orientations of the app, for each device of [iOS devices](#ios-devices). An iPhone lists the orientations of `orientation` in `haylen.json`: both landscape orientations for `landscape`, portrait for `portrait` and every orientation but portrait upside down for `any`. The system picks the orientation that an iPhone app launches in from that list and the orientation of the device, before any code of the app runs, so a landscape app on an iPhone held upright opens in landscape, with its launch screen, without turning. A foldable iPhone shows an app that lists fewer than every orientation in a box of the size of its outer screen on its inner screen, as it does for every app. An iPad lists every orientation, since iPadOS turns and resizes the window of every app with the device and the person, whatever the app lists, and the App Store asks every iPad app to declare them all. While the app runs, its application delegate answers UIKit with the same orientations, or with those of the lock of [`window.lockOrientationAsync`](../lua-api/window.md#windowlockorientationasyncorientation-options) on an iPhone.
- The status bar that the app launches with, as `UIStatusBarHidden` and `UIStatusBarStyle` from `window.statusBar`.
- `CADisableMinimumFrameDurationOnPhone`, without which an iPhone shows no app above 60 frames per second, whatever its display refreshes at and whatever `window.frameRate` asks.
- `CFBundleLocalizations` with [the languages of the app](../core/localization.md#configuring-the-languages) and `CFBundleDevelopmentRegion` with the one that its texts fall back to, for an app with a `localization.folder`.
- `NSHumanReadableCopyright` on macOS and Mac Catalyst from `copyright`, which the panel About of the app shows.
- `LSUIElement` on macOS for an app whose `window.showInTaskbar` is `false`, so macOS never shows its Dock icon, not even while it starts.
- `LSApplicationCategoryType` on macOS and Mac Catalyst from `category`, as [category](#category) lists, which an app without a category leaves out.

Three choices of an app have no key of their own, since only some apps need them, and `infoPlist` and `entitlements` take them:

| Choice | What to write |
| --- | --- |
| A large 3D game that iOS closes for its memory | The entitlement `com.apple.developer.kernel.increased-memory-limit` set to `true` in `platforms.ios.entitlements`, which gives the app a higher limit on the devices with enough memory. The identifier of the app needs the capability in the developer account. |
| An app that needs a strong phone | The key `UIRequiredDeviceCapabilities` in `platforms.ios.infoPlist`, such as `["arm64", "iphone-ipad-minimum-performance-a12"]`, with which the App Store offers the app only to the devices that have them. |
| An app that encrypts more than its own files and its connections | The key `ITSAppUsesNonExemptEncryption` set to `true` in `infoPlist`, with the documents that App Store Connect then asks for. The template says `false`, for an app that encrypts nothing but its own package and its HTTPS connections. Whether that holds for your app is your statement to the store. |

The join follows the rule of [how values merge](#how-values-merge): a key that the template, the engine, a plugin and the app give with different values stops the preparation with every origin, so an app that words a key in its own way puts it in its own `Info.plist` through `files` and leaves it out of the plugins, or gives the plugin the words through its parameters. The verification reads the built bundle: its architectures, the frameworks it links, the classes of the plugins, the `Info.plist` keys, the entitlements it is signed with, the privacy declarations and the resources of the plugins.

The asset catalogs of the template carry the Haylen icons, which an app with [an icon of its own](#the-icon-of-the-app) replaces, the gradient symbol on the navy `#07112F` of the brand. The iOS icon is an opaque full square that the system masks. The macOS icons put the symbol on a navy rounded plate with a soft drop shadow, on the grid of macOS icons, with every size drawn on its own. The layered tvOS icons have an opaque navy back layer and the symbol on a transparent front layer. The top shelf images show the horizontal logo with its white wordmark on navy.

### Signing on this Mac

An app for macOS or Mac Catalyst signs ad hoc, without an account at Apple, so everybody builds and runs it. Apple allows some entitlements only to an app that a development team signed, and macOS does not start an app that holds one of them without a provisioning profile, [as Apple describes](https://developer.apple.com/documentation/technotes/tn3125-inside-code-signing-provisioning-profiles). How the app signs therefore decides what it declares, and a Debug and a Release build declare the same:

| Entitlement | Without a team | With a team |
| --- | --- | --- |
| Those of the App Sandbox, of the hardened runtime and of the debugger, whose names start with `com.apple.security.`, such as `com.apple.security.device.camera` | Declared. | Declared. |
| The application groups in `com.apple.security.application-groups`, from `storage.appGroups` and from plugins | Left out. | Declared. |
| Every other one, such as `aps-environment` of push messages, `com.apple.developer.icloud-container-identifiers` of iCloud, `com.apple.developer.associated-domains` and `keychain-access-groups` | Left out. | Declared. |

The team is the one that signs the builds of devices. An app that declares one of the last two rows signs with it automatically, where `platforms.apple.provisioning` says what Xcode may create, as for a device, and every other app keeps the ad hoc signature, also with a team. A build that leaves an entitlement out names it in a warning, with the reason and the key of the team that brings it back. While that app runs, the calls that need the entitlement fail with the code `unsupported`, and `data.missing` lists it, as `storage.shared` and the [requirements of plugins](../platform/plugins.md#apple-requirements) do. A build with a team stops with what to do when Xcode has no profile for it. The app extensions of the plugins follow the same rule, and an app on a simulator keeps every entitlement, since a simulator asks for no profile.

The disk image of the format `dmg` carries no provisioning profile, so it takes no app that signs with a team for its entitlements. Package such an app as `pkg`, or build the disk image without the team.

### iOS devices

The key `platforms.ios.devices` of `haylen.json` names the devices that the iOS app runs on: `"iphone"`, `"ipad"` or both, which is the default. An app that ships for iPhones alone, such as one without screenshots of the iPad for the App Store, names `["iphone"]`, and the project that the backend generates archives for the App Store as it is.

```json
{
    "platforms": {
        "ios": {"devices": ["iphone"]}
    }
}
```

- The device family of the Xcode project, `TARGETED_DEVICE_FAMILY`, is `1` for iPhones, `2` for iPads and `1,2` for both, and the `buildSettings` of the `apple` section never set it.
- The `Info.plist` lists the orientations of each device: `UISupportedInterfaceOrientations` with the orientations of `orientation` for iPhones and `UISupportedInterfaceOrientations~ipad` with every orientation for iPads beside it, and for an app of iPads alone every orientation in `UISupportedInterfaceOrientations`, which the system reads on every device without a key of its own.
- No `Info.plist` asks iPadOS for full screen with `UIRequiresFullScreen`, which Apple deprecated in iPadOS 26 and which iPadOS is to ignore. Every iPad app runs in every window that iPadOS gives it, with the scene that the engine follows at every size, and the engine keeps the design of an app of one orientation whole in a window of the other shape, as the [orientation guide](../platform/orientation.md#tablets-turn-and-resize-every-window) describes.
- An app for iPhones alone also runs on iPads, in the iPhone compatibility mode of iPadOS, while an app for iPads alone does not install on an iPhone.
- The command `haylen app run --target ios-simulator` takes a simulator of the devices of the app: a booted one of them, or else the first iPhone, or the first iPad for an app of iPads alone. A `--device` that names an iPhone for an app of iPads alone stops with a sentence that says so, on a simulator and on a device.
- The Mac Catalyst app is the iPad app on a Mac, so the target `catalyst` of an app for iPhones alone stops before anything builds with a sentence that says to add `"ipad"`. An app of iPads alone builds its Mac Catalyst app with the device family `2`.
- The command `haylen project inspect --target ios` shows the devices with their origin, the key of `haylen.json` or the default of the backend.

## The Android project

The Android backend serves the target `android`, which builds one APK for phones, tablets and Android TV with every ABI of the target, `arm64-v8a`, `armeabi-v7a` and `x86_64`, or with the ones that `--architecture` names, while `app run`, `app test` and `app check` build only the ABI of the device that the app plays on. It resolves one project per ABI, each with the slice of its ABI in the Android SDK, and generates the whole Gradle project of the app into `build/apps/<app>-<hash>/android-<config>/project/`. The developer customizes it only through the section `platforms.android` of `haylen.json`:

| Key | Value |
| --- | --- |
| `manifest` | The `permissions` that the manifest adds, each a name or an object with its `name` and the newest API level it applies to, `maxSdkVersion`, the `removedPermissions` that the merged manifest leaves out, the `applicationAttributes` of the `<application>` element and the `activityAttributes` of the activity by their names without the `android:` prefix, such as `{"largeHeap": "true"}` and `{"windowSoftInputMode": "adjustResize"}`, and the `features` of the device by their names, each `true` when the app requires it and `false` when it only uses it, such as `{"android.hardware.touchscreen": true}`. The key `profileable` is `true` by default and lets the profilers of a connected computer read the app. |
| `targetSdkVersion` | The API level that the app targets, 37 by default, from the oldest API level of the app up to the 37 that the engine compiles against. A value outside that range stops the preparation with both values and where they come from. |
| `xrStart` | How a headset starts an app that turns on `xr.openXr`: `panel`, the default, as a panel whose immersive sessions show through a spatial container of OpenXR, or `immersive`, with the whole view for the app, as [the OpenXR guide](../xr/openxr.md#android) describes. The key stops the preparation for an app without `xr.openXr`. |
| `minify` | Whether a release build keeps only the code and the resources that the app reaches, through R8, `true` by default. An app whose libraries break under R8 sets it to `false`. |
| `gradleProperties` | Properties of `gradle.properties`, such as `{"org.gradle.jvmargs": "-Xmx8g"}`, which win over the ones of the backend. |
| `minimumSystemVersion` | The oldest API level of the app, the `minSdk`. |
| `architectures` | The ABIs that a build without `--architecture` builds, all three by default, such as `["arm64-v8a"]`. An `--architecture` that names an ABI outside the list stops with both owners. |
| `files` | Files and folders of the app by their paths in the project, which replace the files of the template there, such as `{"app/src/main/res/drawable/banner.xml": "art/banner.xml"}` for the Android TV banner. |

The generated project holds:

- The scripts of the template, with the identity, the `version`, the `build`, the orientation and the status bar of `haylen.json`, the ABIs of the product, the NDK of the engine, which strips the debug information of the native libraries from the APK, and the parts of the plugins: their modules in `plugins/<id>/`, their Maven repositories, their Gradle plugins, their manifest placeholders and the files they place, as the [plugin guide](../platform/plugins.md#android) describes.
- `app/src/main/assets/app/`: the package with `haylen-package-index.json`, the list of its files, because Android cannot list asset folders recursively. In the Release configuration it holds the protected release instead, a flat folder that Android lists itself.
- `app/src/main/assets/haylen-plugins.json`: the plugins with a native Android part in [load order](../platform/plugins.md#load-order), with the values of their parameters.
- `app/src/main/res/`: the splash resources of `haylen.json`.
- `app/src/main/jniLibs/<abi>/`: the prebuilt native libraries of the app and its plugins.
- `native/CMakeLists.txt`: the native code of the app, which the external native build of Gradle compiles for every ABI against the CMake package of the Android SDK of that ABI. It builds `haylen-app`, the library of the app that the activity loads in every configuration, from the sources of the `cpp` section of a C++ app or from the Lua player of the SDK, with the bootstrap in a release and the [engine parts](#engine-parts) of the plugins, and the native libraries of the app and its plugins that build from a CMake project.
- `native/HaylenAppPlugins.cpp`: the list of the engine parts that the library links in, as [engine parts](#engine-parts) describe.
- `native/HaylenAppNativeLibraries.cpp`: the list of the [native libraries](#native-libraries) that the library links statically, which is empty, since Android loads them at run time.
- `asset-packs/<name>/`: the asset packs of a release, as [release builds](#release-builds) describe.
- `local.properties`: the Android SDK and the CMake of this machine, which the external native build takes instead of an older CMake of the Android SDK.

The values reach the scripts as Kotlin strings, the manifest as XML text and the properties as ASCII with `\uXXXX` escapes, so any text survives. Gradle builds the project with its outputs, its project cache and the trees of its native build in `build/apps/<app>-<hash>/android-<config>/build/`, and the APK, with the bundle of a release whose packs Google Play delivers, goes to `products/` next to it under the identifier of the app. Gradle receives the signing keys of the app through its environment, so no password reaches a file of the project or a command line.

The app module depends on `dev.haylen:haylen` from the Maven repository of the Android SDK, which brings GameActivity, AppCompat, the activity library and core. The `minSdk` is the API level that the resolution settles, and at least the 27 that the engine library needs. Release builds sign with the upload key of the app, as [signing](#signing) describes, and R8 shrinks their code and resources unless `minify` is `false`.

Some values of the project stay with the backend, because the engine SDK or the platform needs them, and every other value is a choice of the app:

| Value | Why it stays |
| --- | --- |
| `compileSdk` 37 | The `haylen` library is compiled against it and requires it of the app module. |
| `ndkVersion` | The native libraries of the app link against the engine SDK, which this NDK built. |
| The versions of the Android Gradle plugin, Kotlin and Gradle | The Android libraries of the engine are built and tested with them. The versions of the Android Gradle plugin and of Kotlin live once in the version catalog `engine/platform/android/gradle/libs.versions.toml`, which the Android projects of the engine and the backend read. |
| Java 17 of `compileOptions` | The Android Gradle plugin compiles with it. |
| `ANDROID_STL=c++_static` and flexible page sizes | The engine SDK links the C++ runtime statically, and Google Play requires libraries that load on devices with 16 KB pages. |
| `noCompress` of `hpak` | The runtime reads the shards of a protected release in place in the APK. |
| `android.useAndroidX` | The `haylen` library is built on AndroidX. `gradleProperties` may repeat it, and a value that contradicts it stops with both owners. |
| `kotlin.project.persistent.dir` | The tooling keeps the cache of Kotlin in the build folder of the product, outside the project. |
| `glEsVersion` 3.0 of the engine library | OpenGL ES 3 is the graphics API that the engine draws through where Vulkan does not start. |

Java looks up the native method of a class in the library of the app only when it first calls it, so a library that lacks one crashes the app then. Every JNI function of the runtime lives in `engine/src/runtime/android/JniExports.cpp` next to `JNI_OnLoad`, which every library that links the runtime keeps, so the library of a Lua release or of a C++ app holds them all, as the player of the `haylen` library does. The verification of an Android build reads the compiled classes of the Android libraries of the SDK and fails when the library that the activity loads, in any ABI of the APK, lacks `JNI_OnLoad` or the JNI function of a native method that a class of the engine declares. In the other direction, the runtime looks up the static methods of the `haylen` library by name in `JNI_OnLoad`, and R8 shrinks the code of a release, so the library hands apps the rules of `consumer-rules.pro`, which keep each of those methods, and a test of the repository fails when the rules miss a class or a method that the C++ of the runtime looks up.

The manifest declares the normal permissions `INTERNET`, `ACCESS_NETWORK_STATE` and `VIBRATE` by default, which Android grants at the install without asking, and no permission that the person grants at run time. Network access, the network events and the rumble of gamepads need them, since the engine library declares no permission. An app that does not use a feature names its permission in `removedPermissions` of `platforms.android.manifest`, and the merged manifest then leaves it out whichever library brings it. A feature whose permission is missing logs once what is missing and does nothing or fails, as the [plugin guide](../platform/plugins.md#android-requirements) describes. The `<application>` sets `android:enableOnBackInvokedCallback`, which lets the back callback of `HaylenActivity` play the predictive back animation of the system.

Every build declares `android:allowBackup="true"`, the default of Android. The system then copies the saves, the preferences and the files of the app to the Google Drive of the person about once a day, as long as they take less than 25 MB together, and it brings them back when the person installs the app again or sets up a new phone. The person turns this on or off in the settings of the phone, and Android 9 and later encrypt the copy with the lock of the screen. The downloaded content and the caches stay out of it. An app that keeps something that must not leave the phone sets `allowBackup` of `applicationAttributes` to `"false"`, and the saves then go with the app when the person removes it.

Every build declares `<profileable android:shell="true" />`, so Perfetto and `simpleperf` measure the release that people get, on Android 10 and later. Only a computer reaches the app this way, once the person turned USB debugging on and accepted that computer. The profilers read call stacks and times and never the memory of the app, so no data of a person leaves the phone. An app that wants no profiler sets `profileable` of `platforms.android.manifest` to `false`.

The manifest declares `HaylenActivity` with these attributes, which `activityAttributes` may repeat but not change, since the engine needs them. A value that contradicts one stops the preparation with both owners named:

- `android:name`, the activity of the engine, which runs the app.
- `android:exported`, so the launcher starts the activity.
- `singleTop`, so the launcher icon brings back every screen that shows over the app, such as a purchase.
- Every change of the configuration in `android:configChanges`, so a new language, font size or display keeps the app running instead of starting it again. A change that no app can declare there, such as the theme overlay of a new palette of the system, relaunches the activity, and the new activity joins the app as it runs, so the app keeps its state there too.
- `android:screenOrientation` from `orientation` of `haylen.json`, which the activity attributes may repeat but not change either.
- The meta-data `android.app.lib_name` of the activity and `dev.haylen.library` of the application, both set to the native library of the app: `haylen`, the Lua player of the haylen library, for the debug builds of Lua apps, and `haylen-app`, the library of the app, for C++ apps and the release builds of Lua apps, whose APK leaves the Lua player out. GameActivity loads the library that the first names, and the engine loads the library that the second names when a plugin holds it before any activity starts, as [the engine without a window](../core/lifecycle.md#the-engine-without-a-window) describes.
- The meta-data `dev.haylen.statusBar` and `dev.haylen.navigationBar`, which launch the activity with the system bars of `haylen.json` until the engine applies them. Without them, both bars start hidden.
- The categories `LAUNCHER` and `LEANBACK_LAUNCHER` and the TV banner, which a build for watches or cars changes, as [watches and cars](#watches-and-cars) describe.

The manifest declares a touchscreen, the screen orientations, Android TV and a gamepad as optional features unless `features` requires one, so the same APK serves phones, tablets and Android TV. An app whose `category` is `game` declares `android:isGame`, which gives it the game mode and the game dashboard of Android, and `applicationAttributes` sets it to `false` for an app that wants neither. The links, the files and the notifications that open the app go to `HaylenLinkActivity` of the `haylen-links` library of the plugins that receive them, and the manifest takes its intent filters from their `urlScheme` and `fileType` contributions. So an app without such plugins has no exported component besides its launcher activity. The manifest declares `HaylenPluginProvider`, which starts the plugin classes when the process starts, only for an app whose plugins have one.

### Watches and cars

The stores of watches and cars take a build of their own, whose manifest requires the hardware of those devices, so Google Play offers it to them alone. A build profile whose `formats` name `wear` builds the app for the watches of Wear OS, and one whose `formats` name `automotive` builds it for the cars of Android Automotive OS. Every other build serves phones, tablets and Android TV from one APK and packages as `bundle`.

```json
{
    "profiles": {
        "phone": {"formats": ["bundle"]},
        "watch": {"formats": ["wear"]},
        "car": {"formats": ["automotive"]}
    }
}
```

```sh
haylen app package ~/apps/my-game --target android --profile watch
haylen app package ~/apps/my-game --target android --profile car
```

Each profile builds in a folder of its own, so the same app builds once for each kind of device, and each bundle takes the name of its format in `dist/`, such as `com.example.game-wear.aab`. One build serves one kind of device, so a profile names at most one of `wear` and `automotive`, and a build packages only in the format of its devices, while `apks` installs the APK set of any build. The builds share one application id, and Google Play takes each `versionCode` of an id once, so each kind of device counts in a range of its own above the `build` of `haylen.json`. An app with a build for watches or cars therefore keeps its `build` below 700000000, and a higher one stops the preparation of that build.

| Build | `versionCode` | With `build` 12 |
| --- | --- | --- |
| Phones, tablets and Android TV | The `build` | `12` |
| `wear`, and the Wear OS app of a [companion](#companion-apps) | 700000000 more than the `build` | `700000012` |
| `automotive` | 1400000000 more than the `build` | `1400000012` |

The manifest of each build differs from the one of phones in these ways:

| Build | Manifest |
| --- | --- |
| `wear` | Requires `android.hardware.type.watch`, marks the app with the meta-data `com.google.android.wearable.standalone`, so the watch runs it without an app on a paired phone, and adds the normal permission `WAKE_LOCK`. The app module depends on `dev.haylen:haylen-wear`, which follows the [ambient mode](../lua-api/window.md#windowambient) of the watch through the observer of Wear OS, so the apps for phones carry none of the libraries of Wear OS. The TV launcher, the TV banner and the optional feature of Android TV stay out. |
| `automotive` | Requires `android.hardware.type.automotive`. The TV launcher, the TV banner and the optional feature of Android TV stay out. A car lists a media app and an app of templates through the service that it binds to, the media browser of a media app or the car app service of the Car App Library, so when a plugin brings such a service, in the manifest of its module or in an `android.manifest` contribution, the activity of the engine leaves the launcher. The plugin that shows the templates adds the `CarAppActivity` of the Car App Library to the launcher in this build, and the preparation stops when no plugin does, since nobody could open the app in the car. The descriptor that tells the car what the app shows joins the `android.automotiveUses` contributions of every plugin, in this build and in the builds of phones that Android Auto shows. |

A key of `features` that makes the hardware of the build optional stops the preparation, since the build exists for those devices. The ambient mode needs `WAKE_LOCK`, so a watch app that removes it in `removedPermissions` stays on the screen without an ambient mode of its own and logs once what is missing. The verification of a build for watches or cars checks that the merged manifest requires the hardware of its devices and holds what its format adds, the meta-data of the standalone app, `WAKE_LOCK` and the library of the ambient mode on watches.

The command `haylen devices` lists the emulators of watches and cars that the Device Manager of Android Studio made on this machine while they are off, and the desktop head unit of Android Auto when the Android SDK holds it, so their names are at hand. A run plays on an emulator once it runs, and on the head unit through the phone that it connects to, as the error of `--device` says for each. The checks of the car apps of the repository run on the emulator of Android Automotive OS. The projection of Android Auto from a phone, which the head unit shows, needs a phone with Android 11 or later, and no check of the repository proves it.

The resources are vector drawables of the Haylen brand, which an app with [an icon of its own](#the-icon-of-the-app) replaces with its pictures. The adaptive launcher icon has the gradient symbol inside the safe zone of its foreground, over `ic_launcher_background`, the navy `#07112F` of the brand. Its monochrome layer has the silhouette of the symbol, which launchers tint for themed icons. The Android TV banner shows the horizontal logo with its white wordmark on the same navy.

### Companion apps

A companion is the app of a watch that comes with the app of the phone and runs without the engine, which a plugin brings with the contribution [`companionApp`](../reference/plugin-json.md#companion-apps). The engine runs on no Apple Watch, whose watchOS lacks Metal, Game Controller and AudioToolbox, so the watch app of iPhones is SwiftUI, and on Android the companion is a Wear OS app of its own next to the build of phones, while a build for watches of the profile `wear` runs the whole app on the watch instead. An app has one companion at most, from one plugin.

| Platform | Product |
| --- | --- |
| iPhone | The Apple project adds a watchOS app target named after the companion, which builds the SwiftUI sources of the plugin with the bundle identifier of the app followed by `.watchkitapp`, the version and build of the app, the name of the app, the icon of the iPhone app from its asset catalog or from the one that `platforms.ios.files` gives, the app groups of [`storage.appGroups`](../core/storage.md#app-groups) and the entitlements of the plugin, signed like the app, and the iPhone app embeds it in its folder `Watch`. Its optional WidgetKit extension, the complications and the widgets of the Smart Stack, builds with the identifier of the watch app followed by `.widgets`, the same entitlements and the keys of `widgetsInfoPlist` joined with those of the backend, and the watch app embeds it. The watch app takes the oldest watchOS of the contribution, and an app for iPads alone, which pair with no watch, stops the preparation. |
| Android | The Gradle project holds the Wear OS application module of the plugin at `companions/<name>/` as the project `:companions:<name>`, whose build script takes the application id and the version name of the app, the [version code](#watches-and-cars) of a build for watches and the keys that sign the app, so Google Play and the watch take it as the watch app of the same app. Its manifest takes the name of the app and its resources the launcher icon of the phone app, the one of the template or the one that `platforms.android.files` gives, and the project pins the Compose compiler of the Kotlin of the engine, whose plugin the module applies without a version. It builds with the app into `<identifier>-companion.apk` of the products, and the format `bundle` packages its bundle `<identifier>-companion.aab` next to the bundle of the app. The build of the profile `wear` stops with a companion, and the build of `automotive` leaves it out, since a car pairs with no watch. |

The verification checks the companion of each build. On iPhones it checks that the app embeds the watch app with the identifier `<identifier>.watchkitapp`, the companion identifier, the version and the build of the app, and that the signature of the watch app holds. On Android it checks that the Wear OS app has the application id and the version name of the app and the version code of a build for watches, requires `android.hardware.type.watch` and is signed with the key of the app.

The command `haylen devices` lists the watch simulators that pair with an iPhone simulator and the Apple Watches paired with an iPhone of this Mac, without a target of their own, since the watch app installs with the iPhone app, and the Wear OS emulators among the Android emulators.

The command `haylen app run` installs the companion with the app of the phone, on the watch that `--watch` names or else on the watch paired with the phone. On an iPhone simulator that is the watch simulator of its active pair, which the run boots without a window when it is off and shuts down at its end, and on an iPhone the active Apple Watch of the iPhone, through devicectl as Xcode does, since watchOS installs a watch app on its own only when the person turned on the automatic installs. Android does not report which watch a phone pairs with, so the run installs the Wear OS app on the only watch that adb reaches besides the phone and asks for `--watch` when it reaches several. A phone that pairs with no watch, or a run that reaches none, runs the app without the companion and says so. The command `haylen app test` runs the UI tests of the companion on the same watch after the tests of the phone, as [the UI tests of watches](testing.md#watches) describe.

### App Clips

An App Clip is the small app of iOS that the system installs on demand, from a link in Safari, Messages or Maps, an App Clip Code, an NFC tag or a QR code, and that hands over to the full app once the person installs it. A plugin of the app brings it with the contribution [`appVariant`](../reference/plugin-json.md#app-variants), such as the local plugin `app` of the app. It runs the engine with the code of the app and the part of the content that the contribution keeps, and the app tells it apart with [`haylen.appVariant()`](../lua-api/haylen.md#haylenappvariant). Android has no such product, since Google Play ended its instant apps. An app has one App Clip at most, from one plugin.

The Apple project adds the target `AppClip`, an app that the system installs on demand, which compiles the sources of the app with its frameworks, its Swift packages and the Apple parts of its plugins, without its app extensions and its watch app:

| Part | Value |
| --- | --- |
| Identity | The bundle identifier of the app followed by `.Clip`, the name, the version and the build of the app, signed like the app. |
| Oldest iOS | The `minimumSystemVersion` of the contribution, never older than the one of the app, or the one of the app. |
| `Info.plist` | The one of the app, with the keys of the contribution and the keys of `NSAppClip`, which ask for no notification and no confirmation of the location unless the contribution asks for them. The engine reads the key `NSAppClip` to tell that the App Clip runs. |
| Entitlements | The app groups of [`storage.appGroups`](../core/storage.md#app-groups), through which the full app takes over what the App Clip saved, its parent app in `com.apple.developer.parent-application-identifiers` and the entitlements of the contribution, such as the `appclips:` domains of its links. The app names its App Clip in `com.apple.developer.associated-appclip-app-identifiers`. |
| Content | In Debug the package of the app with the assets that the contribution keeps, the splash logo and the folder of `localization`, and in Release the protected release of that package, which the tooling builds with the keys of the app into `release/apple-clip/` of the build folder, so the bootstrap of the app, which both targets compile, opens it. |

The app embeds the App Clip in its folder `AppClips`, and `haylen app package` archives it inside the app. The verification checks that the app embeds the App Clip with the identifier `<identifier>.Clip`, the version and the build of the app and the key `NSAppClip`, and that its signature holds. In Release it checks that the App Clip ships its content only inside its protected release, and that it stays within the size that the App Store accepts: 15,000,000 bytes, or 100,000,000 bytes when it runs on iOS 17 or newer and its `invocations` are `digital` alone. The verification counts every file of the App Clip with the largest slice of each universal binary, since the App Store measures the App Clip that it thins for one device. The App Store also keeps only the images of that device from the asset catalogs, so the size that the verification counts is never smaller than the one of the App Store. The code of the engine counts toward the limit, so an App Clip keeps only the content of the moment that it serves.

## The web site

The web backend generates the project of the site into `project/` of the product:

- The page files of the template, `index.html`, `loader.js` and `loader.css`, with the files of `platforms.web.files` in their place or next to them, and the splash of the engine, `haylen-splash.css` and `haylen-splash.js`, from next to the runtime. The page takes the fallback language of `localization` in `haylen.json` as its `lang`, in the form of BCP 47 such as `pt-BR`, or `en` without one, so screen readers and the translation of browsers read it right, and a page that `files` gives sets it where it writes `{{LANGUAGE}}`. The title of the page is the `name` of the app, which search engines and the previews of links read, where the page writes `{{NAME}}`.
- The web module of every plugin with the files of its folder under `plugins/<id>/`, and `haylen-plugins.json`, which lists those plugins in load order with the scripts of their SDKs, and the scripts of the plugin folders that the page and the service worker load under `plugin-scripts/<id>/`, which the release keeps as they are, so their hashes hold.
- The policy of the site: the Content Security Policy in a `<meta>` element where the head of `index.html` holds the mark `{{HEAD}}`, next to the link of the manifest and the import map of the web modules, and `headers.json`, which names the headers that the server sends, as [headers of the site](#headers-of-the-site) describes.
- The web app manifest `manifest.webmanifest`, with the name, the language and the splash background of `haylen.json`, a page that opens on its own as an app, and the keys of the `web.manifest` contributions and of `platforms.web.manifest`.
- The service worker `haylen-service-worker.js`, which imports the scripts of the `web.serviceWorker` contributions and which the page registers, when plugins add any, and the JSON files of the `web.wellKnownFile` contributions in `.well-known/`.
- The splash logo and `config.json`.
- In the Debug configuration, `app.zip`, the zipped package that the runtime of the app plays.
- The CMake project of the runtime of the app in `runtime/`, which `haylen_add_app` links against the web SDK with the pinned Emscripten in every configuration, with the [engine parts](#engine-parts) of the plugins and their list `runtime/HaylenAppPlugins.cpp`, with the empty list of the [native libraries](#native-libraries) that it links `runtime/HaylenAppNativeLibraries.cpp`, and with the protected release and the bootstrap of the app for a release.

The viewport, the canvas and the styles of the page are choices of the app, which it changes through its own `index.html` and `loader.css` in `files`. Some files stay with the backend: `config.json` and `runtime/CMakeLists.txt` come from `haylen.json` and the contract of the runtime, and the link options of the runtime, the version of Emscripten and the minification of the scripts of a release come from the web SDK and the verification of releases, so `files` replaces none of them.

The build writes the site into `products/`: the page files, the runtime with the processor of its audio output and the worker of its content store, the part of a release that ships with the page in `app/`, and `config.json` with the size of every download, so the loader shows progress when the server sends no length. The verification checks the page with its policy and its runtime, every plugin with a web module in `haylen-plugins.json` and the files of the start in the sizes of `config.json`, and in the Release configuration the [address of every file](#addresses-that-change-with-the-content) and anything that a release never holds. The run serves the site, in development with the development server on the same port.

The generated site uses `wasmEncoding: "identity"` in `config.json` and loads `haylen.wasm`. A static deployment can serve the module as a gzip file. Set `wasmEncoding` to `"gzip"`, store the encoded file as `haylen.wasm.gz`, use the encoded filename and byte count in `sizes`, and add `haylen.wasm.gz` to `addresses` with an address of its own. The page names `config.json` by its digest too, so write the new digest of `config.json` into `index.html` after that. Serve the file as gzip data without an HTTP `Content-Encoding` header. The loader counts the downloaded bytes, then decompresses the module in the browser before passing it to the page or Worker runtime.

### Addresses that change with the content

A browser keeps the files of a site in its cache, and a new build has files of the same names. So a release names each file by an address that changes with its content: its path, `?v=` and the first 16 hexadecimal digits of the SHA-256 of the file, such as `haylen.js?v=5e884898da280471`. A server reads only the path, so the files keep their names and a host needs no setup. The build writes the addresses last, after it minified the scripts, so nothing may change a file of the site after the build:

- `index.html` names the styles, the scripts, `config.json` and every other file of the site that its `href` and `src` name, those of the app included.
- `config.json` lists in `addresses` the files that the loader and the runtime ask for later: the WebAssembly module, the manifests of the release, `haylen-plugins.json`, the audio processor, the workers and the notices.
- The import map of the page leads every web module of a plugin to its address, under the name `haylen-plugin:<id>` and under its plain path alike. So a module that imports another one beside it loads the same address as the page, and no module loads twice.
- `haylen-plugins.json` and the service worker name the scripts of the plugins.

Everything hangs from `index.html`, so an old page opens the whole old build and a new page the whole new one. The shards keep their plain names, since a shard with other content takes another name. The page, `headers.json`, `manifest.webmanifest`, `haylen-service-worker.js` and the files of `.well-known/` keep theirs too, since the browser or the server asks for them by name.

The site of a Debug build has no `addresses`, and its page loads every file by its name. That is the one rule: a page without `addresses` uses the names, and a page with `addresses` stops at a file that they leave out, with a sentence that names it. The command `haylen app verify` compares every address of a release with the content of its file. The [content guide](../content/content.md#serving-a-release) lists the cache lifetimes and the order of an upload.

### Headers of the site

The Content Security Policy starts from what the runtime needs: scripts and WebAssembly from the site, the blobs of the splash and the videos, inline styles, workers from the site, `'none'` for objects, and any server for connections, since apps reach their own servers through HTTP, WebSocket and WebTransport. The plugins add the addresses of their scripts and the sources of their `web.policy`, the hash of the import map joins `script-src`, and an app whose `xr.modes` names immersive modes allows the feature `xr-spatial-tracking` of WebXR for its own origin. A `<meta>` element carries the whole policy on any host. It stands before every script and style of the page, since a policy covers only what follows it, and `haylen app verify` checks its place and that it names the import map by the hash of its text.

A page cannot carry everything. The Permissions-Policy, the isolation headers and the directives `frame-ancestors`, `report-uri` and `sandbox` work only as headers, so `headers.json` names those, and the server of the site sends each of them with every file:

```json
{
    "headers": {
        "Content-Security-Policy": "frame-ancestors https://portal.example.com",
        "Permissions-Policy": "payment=(self \"https://pay.example.com\")"
    }
}
```

These headers come from `haylen.json` and the plugins alone, never from the content of a build. So a server that took them once needs them again only when the policy of the app changes.

A dedicated worker takes its policy from the headers of its own file, never from the page. So the workers of the runtime, which run only scripts of the site, run without a Content Security Policy. An app that wants a stricter site sends the policy of the `<meta>` element of `index.html` as a header with every file too. The hash of the import map changes whenever a web module of a plugin changes, so such a server takes that header again with every build, or the browser refuses the import map and no web module of a plugin loads. The directive `report-uri` reports only what the policy of a header refuses, so an app that collects reports needs that header as well.

The commands `haylen app run --target web` and `haylen serve` send them. A host of static files takes them through its own configuration, such as `add_header` of nginx or `Header set` of the Apache HTTP Server, once for every header of the file. The files of `.well-known/` go out with the type `application/json`, which the stores read. The stores read them only at the root of a domain, so a site in a folder of a domain, such as `https://example.com/games/sky/`, runs from there as it is, and its `.well-known/` goes to the root of that domain. The [content guide](../content/content.md#serving-a-release) lists how long caches may keep each file.

## Windows and Linux

The desktop backend generates the CMake project of a Windows or Linux app from the template of its platform, builds it with CMake against the desktop SDK of this machine in `build/` of the product and installs the app into `products/`. It builds only on a machine of the system of its target. Lua and C++ apps share the project, and only the call of `haylen_add_app` differs, as the [embedding guide](embedding.md) describes.

| File in `project/` | Contents |
| --- | --- |
| `CMakeLists.txt` | The project of the template, which includes `app.cmake`, installs the app and describes its packages for CPack. |
| `app.cmake` | The values of `haylen.json` as `HAYLEN_APP_NAME`, `HAYLEN_APP_IDENTIFIER`, `HAYLEN_APP_VERSION`, `HAYLEN_APP_DESCRIPTION`, `HAYLEN_APP_COMPANY`, `HAYLEN_APP_COPYRIGHT`, `HAYLEN_APP_WEBSITE` and `HAYLEN_APP_EXECUTABLE`, the executable that starts the app in `HAYLEN_APP_LAUNCHER`, the content, the native libraries and the files of the plugins that the app ships in `HAYLEN_APP_CONTENT`, `HAYLEN_APP_NATIVE` and `HAYLEN_APP_FILES`, the desktop SDK through `find_package(haylen)`, and the target `main` that `haylen_add_app` builds. |
| `HaylenBootstrap.cpp` | In the Release configuration, the bootstrap of the app, which the executable compiles in. |
| `HaylenAppPlugins.cpp` | The list of the [engine parts](#engine-parts) of the plugins and of the optional built-in plugins that the app keeps, which `app.cmake` links into the executable. |
| `HaylenAppNativeLibraries.cpp` | The list of the [native libraries](#native-libraries) that the executable links statically, which is empty, since a desktop app loads them at run time. |
| `resources/` | On Windows, the icon, the resource script, the application manifest and `HaylenApp.h`, the values of `haylen.json` as strings of the resource script. On Linux, the desktop entry, the AppStream metainfo, the icons and, for an app that owns a [type of file](#files-that-open-the-app), its MIME types in `app.mime.xml`. |
| `signing.cmake` | On Windows, the signing of the executable, the installer and the uninstaller, as [signing](#signing) describes. |
| `installer.iss` | On Windows, what the tooling adds to the script of the installer: the entries that take the release of the version before out of the folder of the app, since a changed shard has another name, the option to run the app at the end and, for an app whose plugins declare URL schemes or types of files, the registry entries for them. |

The executable takes the `executableName` of `platforms.windows` or `platforms.linux`, such as `"sky-tool"`, or else the name of the app folder in lowercase dash-case, such as `my-game` for `My Game`, which every package format accepts, or `haylen-app` for a folder name without letters or digits. The installed app is the app as it ships:

```text
build/apps/my-game-1a2b3c4d/windows-debug/products/
  my-game.exe             The executable of the app, with its icon, version resource and manifest.
  app/                    The package, or the manifests and shards of the protected release.
  my-glue.dll             The native libraries of the app.
  licenses/               The notices of what the app ships.

build/apps/my-game-1a2b3c4d/linux-debug/products/
  bin/my-game             A link to the executable.
  lib/my-game/my-game     The executable of the app.
  lib/my-game/app/        The package, or the manifests and shards of the protected release.
  lib/my-game/lib/        The native libraries of the app.
  lib/my-game/licenses/   The notices of what the app ships.
  share/applications/     The desktop entry, named after the identifier.
  share/metainfo/         The AppStream metainfo.
  share/icons/hicolor/    The icons.
  share/mime/packages/    The MIME types that the app owns, for an app that owns a type of file.
```

### Windows

The resource script `resources/app.rc` reads the values of `haylen.json` from `HaylenApp.h` for the version resource, which the properties of the file and the Task Manager show:

| Field | Value |
| --- | --- |
| `CompanyName` | `company` of `haylen.json`. |
| `FileDescription`, `ProductName` | `name`. |
| `FILEVERSION`, `PRODUCTVERSION` | The numbers of `version` followed by `build`, so the version `1.2` of build 7 is `1.2.0.7`. The resource holds numbers up to 65535, and a larger one stops the preparation with a message that names it. |
| `FileVersion`, `ProductVersion` | `version`. |
| `LegalCopyright` | `copyright`. |
| `InternalName`, `OriginalFilename` | The executable. |
| `Comments` | `description`. |

The section `platforms.windows` takes these settings:

| Key | Value |
| --- | --- |
| `executableName` | The name of the executable and of the installer, in lowercase dash-case. |
| `console` | Whether the app runs in the console subsystem with a console of its own, such as a tool that prints, `false` by default. The executable starts at the same entry point of the runtime in both subsystems. |
| `executionLevel` | The rights that the app asks Windows for when it starts: `"asInvoker"` by default, `"highestAvailable"` or `"requireAdministrator"`, which shows the prompt of User Account Control. An application manifest of the app that `files` gives keeps its own level unless the key names another one, which stops the preparation with both owners. |
| `minimumSystemVersion` | The oldest Windows of the app, which the installer checks before it installs, and `10.0.18362` of the SDK by default. Windows 10 and 11 both count their versions as `10.0` with the number of their build, so the key takes that form, such as `"10.0.22000"` for the first Windows 11, and another form stops the preparation. |

The application manifest of the template declares per-monitor DPI awareness, which the engine needs to draw at the density of each display, paths longer than 260 characters, which a Windows with long paths turned on then allows, and the execution level of `executionLevel`, and the build merges it with the manifest of the engine, which declares Windows 10 and 11 and selects the Common Controls of version 6 and UTF-8 as the code page. The engine needs those three, as [the Windows section](embedding.md#windows) of the embedding guide explains. The executable builds in the Windows subsystem, without a console, and links the C and C++ runtime of the configuration of the engine SDK as DLLs. The window of the app and its taskbar button take the first icon of the executable, the one that Explorer shows. The icon is the gradient symbol on a navy plate with rounded corners, every size drawn from the full-size art.

A Release build carries the C++ runtime of the compiler beside the executable: `MSVCP140.dll`, `VCRUNTIME140.dll` and the other DLLs of their family from the folder `VC/Redist` of Visual Studio, whose license lets every app ship them. Windows holds the C library but not this runtime, and the package of Microsoft that installs it for every app asks for an administrator, while a person installs an app without one. Every package of the app, the installer, the MSIX package and the depot of Steam, takes the DLLs with the rest of the folder. The app, the DLLs of its plugins and the libraries of others that ask for the same runtime share the one copy, so memory that one of them allocates is memory that another one frees. A runtime linked into the executable would give each DLL a second one of its own and would still leave out what the DLLs of others need.

The verification of a Release build reads the DLLs that every `.exe` and `.dll` of the app needs before it starts. Each one has to lie beside the file that needs it, or beside the executable of the app for a DLL, or to belong to Windows, which the product name or the build of Windows in the version of the DLL of the system folder tells, since other installers write into that folder too. A DLL that nothing holds fails the verification with its name and the files that need it. An app that links the engine of `--engine-config Debug` only warns, since Microsoft lets nobody ship its debug runtime.

### Linux

The project compiles with Clang and links with lld, the [one toolchain of Linux](build.md#the-toolchain-of-linux), which the desktop SDK of Linux builds with too, so the link optimizes the app with the intermediate code of the SDK. The tooling hands the project the Clang of the path, and a build stops with the command that installs Clang, lld and LLVM when one of them is missing. The project builds against [the sysroot of Linux](build.md#the-sysroot-of-linux) instead of the machine, so the app starts on every distribution with glibc 2.28 or newer, such as Debian 10, Ubuntu 20.04 and later, whatever machine built it. The executable links the C++ library statically. The project installs:

- The executable into `lib/<executable>/`, with the package in `app/` and the native libraries in `lib/`, which the `RUNPATH` `$ORIGIN:$ORIGIN/lib` of the executable names.
- A link `bin/<executable>` to the executable, so desktops start the app by name.
- The desktop entry into `share/applications/`, the metainfo into `share/metainfo/` and the icons into `share/icons/hicolor/`, all named after the identifier of `haylen.json`. The identifier is also the class of the window of the app, so desktops show the name and the icon of the entry for the window.

The executable cannot share the name of those folders, so a Linux build of an app whose executable is `app`, `lib` or `licenses` stops and asks for another `executableName` or folder name. The section `platforms.linux` takes these settings:

| Key | Value |
| --- | --- |
| `executableName` | The name of the executable and of the packages, in lowercase dash-case. |
| `minimumSystemVersion` | The oldest glibc of the app, `2.28` of the SDK by default. Raise it only for a library of a vendor that needs a newer one, such as `"2.34"`. |

The verification of a Release build reads the versions of glibc that every executable and library of the app asks for. It fails when one of them needs a newer glibc than the app runs on, and names the file, the version and the functions that need it. Such a file is mostly a prebuilt library of a plugin.

The verification of every build also reads which libraries each executable and library of the app links. It fails on one that neither [the sysroot of Linux](build.md#the-sysroot-of-linux) nor the app holds, since the app then starts only on a system that happens to hold it, and names the file, its plugin and the library. The plugin [opens such a library while the app runs](../platform/plugins.md#libraries-of-linux), ships it as a `productLibrary`, or requires it of the system in a [`systemLibrary`](../reference/plugin-json.md#libraries-of-linux).

The backend completes `resources/app.desktop` and `resources/app.metainfo.xml` of the template, or the files of the app that `platforms.linux.files` puts in their place. What the file gives wins, with a warning when it differs from `haylen.json`, and the values of `haylen.json` fill what is missing. A translation of an element and an address of another type, such as the one of the bug tracker, stand beside the values of `haylen.json` and replace none of them:

| File | Values of `haylen.json` |
| --- | --- |
| `app.desktop` | `Name` from `name`, `Comment` from `description`, `Categories` from `category` when the app names one, `Exec` from the executable, `Icon` and `StartupWMClass` from `identifier`, and the URL schemes and the MIME types of the files of the plugins in `MimeType`. |
| `app.metainfo.xml` | `id` from `identifier`, `name`, and `summary` and a `description` of one paragraph from `description`, `developer` with the name of `company` and the identifier without its last part as its id, the `launchable` desktop entry, the `categories` from `category` when the app names one, and the `homepage` URL from `website`. |

The metainfo of the template declares the `CC0-1.0` license for the metadata itself, a proprietary license for the app and an empty content rating, which the app changes through its own file. The `.deb` package takes the section of the Debian archive that `category` maps to, as [category](#category) lists, or `misc` without one. The command `appstreamcli validate` checks the metainfo, which needs a `website` in `haylen.json` to pass, and `desktop-file-validate` checks the desktop entry.

### Files of plugins on Windows and Linux

A plugin puts prebuilt binaries and files of its own into the product with the [product contributions](../reference/plugin-json.md#product-contributions) of the core, such as the library and the helper executable of a closed SDK. The desktop backend copies a `productLibrary` beside the native libraries of the app, next to the executable on Windows and into `lib/` on Linux, where the `RUNPATH` finds it, and a `helperExecutable`, a `productFile` at its `destination` and a `license` among the [notices](#the-notices-of-an-app), as `licenses/<name>.txt`, into the folder of the app, next to the executable on Windows and into `lib/<executable>/` on Linux. A Windows helper ends in `.exe`. No two of them, and none of them and a file of the app such as the executable or the folder `app`, take one path, which Windows compares without the case of its letters, so the preparation stops with both owners named. The verification of every build checks that the app holds each of them. The [dedicated server](../network/dedicated-server.md#the-files-of-plugins) of a Windows or Linux machine takes the same files, all in the folder of its executable, and no `launcher`.

A `launcher` names a helper executable of its plugin that starts the app, such as the launcher of an anti-cheat. The Start menu, the desktop shortcut, the last page of the installer and the URL schemes of Windows start it, and so does `bin/<executable>` of Linux, which the desktop entry, the `.deb` and the AppImage start. The launcher starts the executable of the app with the arguments it received. The command `haylen app run` starts the executable of the app itself, so the development session reaches it, and the links and files that it registers start that executable too.

```json
{"type": "launcher", "platforms": ["windows", "linux"], "executable": "vendor-launcher.exe"}
```

### Files of plugins in the player

The player of the SDK runs every app of this machine, so its own folder takes no file of an app. The backend `player` copies every `productLibrary`, `helperExecutable` and `productFile` into `build/plugins/` of the product instead, beside the engine parts of the plugins that the player loads from there. The function `native.load` finds the libraries in that folder, and so does Windows for an engine part that links one. Code that looks for a file or a helper beside the module that holds that code finds it in the player and next to the executable of a Windows or Linux app, while code that looks beside the executable of the process finds it only in the app. On a Mac the player takes the framework or the dynamic library of the slice of macOS of an `.xcframework`, and leaves out a static library, which only the build of an app links. The licenses join the notices that `--licenses` names. A `launcher` has no part in it, since the player starts the app itself.

### Files of plugins on Apple platforms

A `productLibrary` of an Apple platform is a Mach-O library, a framework or an `.xcframework`, from whose slices the Apple backend takes the one of the platform, environment and architectures of the target. An Apple app links one file for all its architectures, so the library names one `file` that holds them all. The type of its Mach-O file decides what the app does with it: the app embeds a dynamic library and signs it with its own identity, and links a static library without embedding it. A dynamic library of iOS, iPadOS, tvOS or visionOS comes in a framework, the only form those systems load. The preparation checks that the slice holds every architecture of the product, was built for the platform of the target and for its oldest system or an older one, and holds no intermediate code of a compiler, and it verifies with `codesign` the signature of a framework that its vendor signed, so a framework that changed after its vendor signed it stops the preparation.

```json
{"type": "productLibrary", "platforms": ["ios", "macos"], "name": "Vendor.xcframework", "file": "apple/Vendor.xcframework"}
```

The files of `productFile` and the licenses of `license` join the resources of the bundle, the licenses in `licenses/`, and never take a name that the app or the system gives the root of the resources, such as `app`, `haylen-plugins.json` or `Info.plist`. A Mac app copies every `helperExecutable` into `Contents/Helpers`, the folder of the helper tools of a bundle, where Xcode signs it with the app and its hardened runtime, which every Mac app of Haylen runs with. The system starts the executable of the bundle, so Apple platforms take no `launcher`.

The privacy manifests of the frameworks that a plugin ships stay in their frameworks, where Xcode reads them for the privacy report of the app. The tooling keeps no list of the SDKs whose privacy manifest and signature Apple requires, since that list names products of others, and App Store Connect checks it when the app is uploaded.

### Files of plugins on Android and the web

The Android backend copies each `productLibrary` of an ABI into `jniLibs/<abi>/` of the generated project, so the APK carries it where `System.loadLibrary` finds it, and every `productFile` and `license` among the assets of the APK, the licenses in `licenses/`. A 64-bit library aligns its loaded segments to pages of 16 KB, which Google Play requires, or the resolution stops with the flag of the linker that aligns them. The web backend links each `productLibrary`, a static archive of WebAssembly objects, into the runtime of the page and copies every `productFile` and `license` into the site, the licenses in `licenses/`. Android and the web start no process of their own, so they declare no `helperExecutable` or `launcher`.

### Links on Windows and Linux

An app opens from a link of a URL scheme that the `urlScheme` contributions of its plugins declare, as the [types of the core](../reference/plugin-json.md#types-of-the-core) describe. Windows and Linux start a new process of the app for every link, with the link after the option `--link`. That process hands the link to the instance of the app that runs already and ends, so the app that runs hears the link as [`linkOpened`](../lua-api/events.md#app-and-plugins), and a process without a running instance plays the app with the link. The window of the app that runs [comes forward](../platform/desktop.md#coming-forward-for-a-link) for the link, unless `window.raiseOnLink` of `haylen.json` is `false`. The shell of Windows reads a link as an address before it starts the app, so a link without a path gains a slash before its query, and `my-game://open?level=3` reaches the app as `my-game://open/?level=3`. An app therefore reads the parts of its links, such as the host and the query, instead of comparing their text.

| Platform | How the scheme reaches the system | How the link reaches the running app |
| --- | --- | --- |
| Windows | The installer registers each scheme under `Software\Classes` of the person, or of every user for an install for every user, with the command `"<app>.exe" --link "%1"`, and removes it with the app. The command `app run` registers the same keys under `HKEY_CURRENT_USER` for the installed app of the products folder, so links work while the app is being made. | The named pipe of the app in the session of the person, `\\.\pipe\haylen-links-<identifier>-<session>`, which the first instance of the app serves. |
| Linux | The desktop entry lists each scheme as `x-scheme-handler/<scheme>` in `MimeType` and starts `<app> --link %u`, which a package installs. The command `app run` writes the entry into `~/.local/share/applications` for the installed app of the products folder and makes the app the handler of each scheme with `xdg-mime`. | The method `Open` of `org.freedesktop.Application` on the session bus, under the name of the identifier of the app and its object path, such as `/com/haylen/runner`, which GIO reaches. Without GIO or a session bus every process keeps its own link. |

### Files that open the app

An app opens the files of the types that the `fileType` contributions of its plugins declare, as the [types of the core](../reference/plugin-json.md#types-of-the-core) describe. Each platform hands the app a file that it can read, so the app hears it as [`fileOpened`](../lua-api/events.md#app-and-plugins) with the path of that file and its name, while the links of other schemes stay `linkOpened`. A file reaches the app the way a link does, so a file that arrives while an app that this app launched plays ends that app, as [`haylen.launch`](../lua-api/haylen.md#haylenlaunchpath-options) describes. The files that the system copies for the app are its own, so it keeps what it needs in its storage before the system empties the folder that holds them.

| Platform | How the type reaches the system | What the app receives |
| --- | --- | --- |
| iOS, iPadOS and visionOS | `CFBundleDocumentTypes` of the `Info.plist`, with `LSSupportsOpeningDocumentsInPlace` set to `false`, and the type in `UTExportedTypeDeclarations` when the app owns it or in `UTImportedTypeDeclarations` otherwise. | The copy in `Documents/Inbox` of the app that the system makes, which the scene of the app receives. |
| Mac Catalyst | The same keys as iOS without `LSSupportsOpeningDocumentsInPlace`, which Xcode refuses to turn off for an app of the Mac. | The file itself, which the scene of the app receives. |
| macOS | `CFBundleDocumentTypes` with the declaration of the type, as on iOS. | The file itself, which the application delegate receives, since a Mac app reads the files that the person opens with it. |
| Android | An intent filter of the `content` scheme and the MIME types of each type on `dev.haylen.HaylenLinkActivity` of the `haylen-links` library. | A copy in the folder `opened` of the cache of the app, which the link activity makes while the grant of the file lasts. |
| Windows | The installer adds the class of the type, named after its identifier, with the command `"<app>.exe" --file "%1"`, lists it among the classes that open each extension and makes it the default of the extensions of a type that the app owns. The MSIX package declares a file type association with the same command. | The file itself, which a new process of the app hands to the one that runs, as it hands a link. |
| Linux | The desktop entry lists the MIME types of each type in `MimeType` and starts `<app> --link %u`. A type that the app owns adds a package of shared MIME info under `share/mime/packages`, which the command `app run` installs with `xdg-mime` for the installed app of the products folder. | The file itself, which a new process of the app hands to the one that runs, as it hands a link. |
| Web | The `file_handlers` of the manifest of the installed web app, which a browser with the File Handling API reads. | A copy in the file system of the module, which the page writes from the files of the Launch Handler API. |

## Signing

Each platform signs its apps with keys that never live in the app repository or a generated project.

| Platform | Key | Where it comes from |
| --- | --- | --- |
| Apple devices | The development team of Xcode. | `platforms.apple.team`, or the variable `HAYLEN_APPLE_TEAM`. What runs on the simulators signs ad hoc, and so does what runs on this Mac, unless its entitlements [need the team](#signing-on-this-mac). |
| Android | The upload key of release builds, and an optional debug key. | `platform/android/keystore/` of the app, which `haylen app sign` writes, or the Gradle properties and variables of continuous integration. |
| Windows | A code signing certificate. | The variables `HAYLEN_WINDOWS_CERTIFICATE` and its password, or `HAYLEN_WINDOWS_CERTIFICATE_THUMBPRINT`. |
| Linux | None of its own. | The repositories that publish `.deb` packages sign their indexes. |

### Android keys

```sh
haylen app sign ~/apps/my-game --target android
haylen app sign ~/apps/my-game --target android --kind debug
haylen app sign ~/apps/my-game --target android --option alias=store --option password="a long secret" --option name="CN=My Company, O=My Company, C=US"
```

The command `app sign` creates the upload key that signs the release builds of an app. With `--kind debug` it creates a debug key of the app instead, which signs its debug builds in place of the debug key of the Android SDK, so every machine of a team builds with the same signature. Its options are `--option` pairs:

| Option | Default | Meaning |
| --- | --- | --- |
| `alias` | `upload` | The alias of the key. |
| `password` | `upload` | The password of the keystore and of the key, at least 6 characters, which `keytool` asks of every keystore. |
| `name` | `CN=Upload, OU=Upload, O=Upload, L=Upload, ST=Upload, C=BR` | The distinguished name of the certificate. |
| `force` | none | The value `true` replaces a key that the app already has, which stays until the new one is complete. |

The command runs `keytool -genkeypair` for an RSA key in a PKCS12 keystore, then exports the certificate as PEM, which is the file that a store asks for when it registers or resets an upload key. The command finds `keytool` in the JDK of `JAVA_HOME`, or else on `PATH`. The key goes into `platform/android/keystore/` of the app as `<kind>.jks`, `<kind>.pem` and `<kind>.properties`, and only the owner of the properties file, which holds the passwords, can read it. The command refuses to replace a key of the app without `--option force=true`, since an app signed with another key cannot update the installed one. The `.gitignore` of the app keeps the folder out of the repository.

The Android backend signs each build type with the key that `platform/android/keystore/<kind>.properties` describes, which names the keystore next to it, and hands the key to Gradle through the environment of the build:

```properties
storeFile=release.jks
storePassword=upload
keyAlias=upload
keyPassword=upload
```

Continuous integration, where the folder does not exist, gives a key through Gradle properties or environment variables instead:

| Gradle property | Environment variable | Value |
| --- | --- | --- |
| `haylen.release.storeFile` | `HAYLEN_RELEASE_STORE_FILE` | The keystore, as an absolute path or a path relative to the app folder. |
| `haylen.release.storePassword` | `HAYLEN_RELEASE_STORE_PASSWORD` | The password of the keystore. |
| `haylen.release.keyAlias` | `HAYLEN_RELEASE_KEY_ALIAS` | The alias of the key. |
| `haylen.release.keyPassword` | `HAYLEN_RELEASE_KEY_PASSWORD` | The password of the key. |

The debug key takes the same names with `debug`, such as `haylen.debug.storeFile` and `HAYLEN_DEBUG_STORE_FILE`. A key needs its four values, and a build whose key has only some of them stops with the ones it lacks. An empty variable counts as none, such as a secret that a workflow does not give a pull request of a fork, so its debug builds go on without the key. The properties file wins over the Gradle properties, and a Gradle property wins over its environment variable. The Gradle properties come from `gradle.properties` of the Gradle home, `GRADLE_USER_HOME`, since the generated project holds none of the developer. A release build without an upload key stops before Gradle runs, with a message that names both ways to add one. A debug build without a key of the app signs with the debug key of the Android SDK.

A workflow keeps the keystore as Base64 in a secret and writes it to a file before the build:

```yaml
env:
  HAYLEN_RELEASE_STORE_PASSWORD: ${{ secrets.ANDROID_KEYSTORE_PWD }}
  HAYLEN_RELEASE_KEY_ALIAS: ${{ secrets.ANDROID_KEY_ALIAS }}
  HAYLEN_RELEASE_KEY_PASSWORD: ${{ secrets.ANDROID_KEY_PWD }}
steps:
  - env:
      ANDROID_KEYSTORE: ${{ secrets.ANDROID_KEYSTORE }}
    run: |
      echo "$ANDROID_KEYSTORE" | base64 --decode > "$RUNNER_TEMP/release.jks"
      echo "HAYLEN_RELEASE_STORE_FILE=$RUNNER_TEMP/release.jks" >> "$GITHUB_ENV"
```

The command `base64 < platform/android/keystore/release.jks` prints the text of the `ANDROID_KEYSTORE` secret. The command `apksigner verify --print-certs` of the build tools of the Android SDK shows the certificate that signed an APK.

### Windows certificates

A Windows app without a signature makes SmartScreen warn the person who installs it. So the Release installs of the Windows project sign every executable and library of the app with `signtool` of the Windows SDK, the native libraries and the binaries of plugins included, while a binary that carries a valid signature of its own, such as the library of a vendor, keeps it, and the installer of CPack signs the installer and its uninstaller through the same script, `signing.cmake`. They use a SHA-256 digest and an RFC 3161 time stamp, which keeps the signature valid after the certificate expires. The certificate never belongs in the project or the repository, so the script reads it from the environment:

| Environment variable | Value |
| --- | --- |
| `HAYLEN_WINDOWS_CERTIFICATE` | A PFX file with the code signing certificate and its private key. |
| `HAYLEN_WINDOWS_CERTIFICATE_PASSWORD` | The password of the PFX file. |
| `HAYLEN_WINDOWS_CERTIFICATE_THUMBPRINT` | Instead of a file, the SHA-1 thumbprint of a certificate in the certificate store of the user, such as one on a hardware token, whose private key never leaves it. |
| `HAYLEN_WINDOWS_TIMESTAMP_URL` | The time stamp server of the authority that issued the certificate, which a signature needs. |
| `HAYLEN_WINDOWS_SIGNTOOL` | Another `signtool` than the one on `PATH` or in the newest Windows SDK. |

Every build decides it from its environment. With `HAYLEN_WINDOWS_CERTIFICATE` or `HAYLEN_WINDOWS_CERTIFICATE_THUMBPRINT` it signs, and a signature that fails stops the install. Without either, the app stays unsigned, and the install of every Release build says so. A workflow of GitHub Actions keeps the PFX file as Base64 in a secret and writes it to a file before the build:

```yaml
env:
  HAYLEN_WINDOWS_CERTIFICATE: ${{ runner.temp }}\certificate.pfx
  HAYLEN_WINDOWS_CERTIFICATE_PASSWORD: ${{ secrets.WINDOWS_CERTIFICATE_PWD }}
  HAYLEN_WINDOWS_TIMESTAMP_URL: ${{ secrets.WINDOWS_TIMESTAMP_URL }}
  HAYLEN_KEYS_DIR: ${{ runner.temp }}\keys
steps:
  - shell: pwsh
    run: |
      [IO.File]::WriteAllBytes($env:HAYLEN_WINDOWS_CERTIFICATE, [Convert]::FromBase64String("${{ secrets.WINDOWS_CERTIFICATE }}"))
      ./haylen.cmd app package my-game --target windows --format installer
```

The guide [installers in CI](ci-installers.md) gives the whole workflow of every platform and explains each secret. The content keys of the app reach the workflow through `HAYLEN_KEYS_DIR`, as [the content guide](../content/content.md) describes, since every release of an app needs the keys of its earlier releases. The command `signtool verify /pa /v my-game-1.0.0-setup.exe` shows the signature of an installer.

## Release builds

The Release configuration builds what an app ships:

- The package, only as the protected release that the content tool of the desktop SDK builds into `build/apps/<app>-<hash>/release/<profile>/`, as the [content guide](../content/content.md) describes. The Lua modules become bytecode, and the shaders of a Windows app carry [the bytecode of Direct3D 11](../graphics/direct3d.md#bytecode-that-ships-with-an-app), those of 3D of the engine and the material graphs without `features` once `haylen.json` lists the features of 3D that the app draws with. The shaders of an app for an Apple platform carry [the Metal libraries of its kind of device](../graphics/shaders.md#load-time), in a Debug build too.
- A binary that compiles in the bootstrap of the app, `HaylenBootstrap.cpp`. The content tool writes it from the key folder of the app, and it seals the content keys, so no key sits in a file of the app.

A release follows the last release of its profile in the build folder, so a build after a small change writes only the shards of what changed. It follows that release only when the same identifier and signing key made it, which the tooling records next to the release, so a release left by an earlier identifier of the app or by keys made again starts afresh with a note. The option `--previous-release` of `app prepare`, `app build`, `app run` and `app package` makes the release of the build follow the one in another folder instead, such as the release that shipped last, which continuous integration keeps, and `content build --previous-release` builds such a release without the app. The Debug configuration ships the package as it is, for development.

A Debug and a Release build of an app declare and integrate exactly the same things. These are the permissions, the keys of the `Info.plist`, the entitlements, the privacy entries, the Android manifest with its network security configuration, the permissions of the browser, the plugins and the capabilities. The two differ only in what development is: optimization, symbols, the development session with hot reload, the debugger, the console and the execution budget, and the protected release with its bootstrap.

```sh
haylen app build ~/apps/my-game --target linux --config Release
haylen app verify ~/apps/my-game --target linux --config Release
haylen app run ~/apps/my-game --target android --config Release
```

| Platform | Release build |
| --- | --- |
| Windows, Linux | Writes the release of the profile `windows` or `linux` and the bootstrap, which `haylen_add_app` compiles into the executable against the desktop SDK, with hidden symbols. Linux links it with `--gc-sections` and ships it stripped, with its symbols in a `.debug` file, and Windows keeps its PDB, both in the [symbols folder](#symbols-for-crash-reports) of the product. The project installs the release in `app/` next to the executable, and neither symbol file. |
| Android | Writes the release of the profile `android` into `app/src/main/assets/app/` of the generated project, a flat folder that Android lists without an index and whose shards the app module keeps uncompressed in the APK, and the bootstrap into `native/`. The external native build of Gradle links the library of the app, `libhaylen-app.so`, with `haylen_add_app` for every ABI against the Android SDK with the bootstrap. The library exports only the entry points of Java and GameActivity, and Gradle strips the library that it packs, while the library as it links stays in the [symbols folder](#symbols-for-crash-reports) of the product and the bundle carries its debug information to Google Play. The manifest names it, so the activity loads it and the Lua player of the `haylen` library stays out of the APK. The release build signs with the upload key of the app, and R8 shrinks the code and the resources of the APK. |
| Web | Places the release of the profile `web` in `app/` of the site, where the shards of the content and of the shaders of each graphics API stay and stream by range. It links the runtime of the app with Emscripten from the web SDK with the bootstrap. The site holds no `app.zip`, and `config.json` names the manifests and the shards of the app domain that every device reads, which the page downloads before the runtime starts, and counts the content that the app needs before it starts. The symbol map and the source map of the runtime stay in the [symbols folder](#symbols-for-crash-reports) of the product and never reach the site. Every other script of the site goes through the terser of the pinned Emscripten: the loader keeps its top-level names, and the web modules of the plugins minify as modules. |
| macOS, Mac Catalyst, iOS, tvOS, visionOS | Writes the release of the profile `apple` into `app/` of the project, which the bundle carries as its resource `app`, and the bootstrap, which the app target compiles into the app that links `Haylen.xcframework`. The Release configuration keeps the debug information in a `.dSYM`, which the [symbols folder](#symbols-for-crash-reports) of the product holds, and strips the app as it builds, so the release that runs is the one that ships. The engine and its dependencies compile with hidden symbols on Apple platforms, so the app exports only the symbols of its own code. |

The verification of a Release build fails when the app holds what a release never may, so `app run` stops before it launches and `app verify` fails in continuous integration. A release never holds:

- A `.lua` file, or the `haylen-package-index.json` of a development package.
- A file of the package as it is, under any name. The splash logo is the one exception, since the system shows it before the engine starts.
- Other files in the release folder than its manifests and shards.
- Symbol files, such as `.pdb`, `.dSYM`, `.debug`, `.map` or `.symbols`.
- A binary with its symbols: the verification checks that the library of an Android app and the executable of a Linux app hold no symbol table and no debug information, and that the WebAssembly module of a site holds no debug information, no name section and no address of a source map.
- Any content key or the signing key of the app, as bytes, as hexadecimal text in either case or as Base64 text.

It also fails when a Windows app needs a DLL that neither the app nor Windows holds, as [Windows](#windows) describes.

### Symbols for crash reports

A crash report of a release names each frame of native code by its address. The symbol files of the build turn these addresses into the function, the file and the line, in the code of the app and in the engine alike. The Release SDKs compile the engine and its dependencies with the file and line of each instruction, as the [build guide](build.md#cmake-options) describes, and every Release build keeps its complete symbol files in one folder, `build/apps/<app>-<hash>/<product>/symbols/`, next to `products/`. They never ship, and each build replaces them.

| Platform | Symbols |
| --- | --- |
| macOS, Mac Catalyst, iOS, tvOS, visionOS | The dSYM of the app, `<name>.app.dSYM`, and the dSYM of each app extension. |
| Android | The library of the app as it links for each ABI, `<abi>/libhaylen-app.so`, with its symbol table and its line tables. The Release build of the bundle sets `debugSymbolLevel` to `FULL`, so the bundle carries the debug information of its native libraries to Google Play in `BUNDLE-METADATA/com.android.tools.build.debugsymbols/`. |
| Windows | The PDB of the executable, `<executable>.pdb`. |
| Linux | The debug file of the executable, `<executable>.debug`, which the stripped executable names through its `.gnu_debuglink` section. |
| Web | The source map of the WebAssembly module, `haylen.wasm.map`, which maps each offset of the code to its file and line, and the symbol map of Emscripten, `haylen.html.symbols`, which names each function by its index. A stack trace of a browser names a frame by both. The module keeps every optimization of the link, since a source map limits none, and the build drops the address of the map from the module that ships. |

A plugin of a crash reporting service finds the symbols in this folder and uploads them to its service. The verification of every Release build proves that the folder resolves the engine: it finds the start of `haylen::core::Engine::frame`, through which every frame of an app passes, and resolves it to that function at a line of `src/core/Engine.cpp`, with what the build already needs on its platform. A dSYM goes through `nm` and `atos` of Xcode and a PDB through DbgHelp of Windows. The tooling reads the symbol table and the DWARF line tables of an ELF file, for Android and Linux, with the Python library pyelftools, since the `addr2line` of binutils misses rows of the line tables that GCC writes with link-time optimization. It reads the WebAssembly module, its symbol map and its source map itself, and it treats every one of these files as hostile input. A release whose symbols lack the line tables of the engine, such as one linked against an SDK built before them, fails with the command that builds the SDK again.

The verification also reads the code that a release ships and its symbols for every folder of the machine that built them, the home folder of the person who builds, with the tools and caches that lie in it, the checkout of the engine with its build folders and tools, the folder of the app, the folders of its plugins, the folder of the SDK, the CPM cache, the folder of the packages of Varn and, on Android, the Android SDK with its NDK, and fails on the first one that it finds, with the file that names it. The compiles of the engine and of the app map these folders to fixed names, as [paths in objects](build.md#paths-in-objects) describes, so a file that names one shows a compile that the maps missed.

| Platform | Files that the verification reads |
| --- | --- |
| macOS, Mac Catalyst, iOS, tvOS, visionOS | Every Mach-O file of the app, its executable, the executables of its app extensions and the native libraries it embeds, and every file of its dSYMs but their relocation maps. |
| Android | Every native library of the APK, the debug information that the bundle carries to Google Play and the library of the app as it links. |
| Linux | The executable, the native libraries beside it and its debug file. |
| Web | Every file of the site but the shards and manifests of the release in `app/`, which are encrypted and signed, and the source map and the symbol map. |

Three outputs keep a folder of the machine that no option of their tools maps, which are known gaps. Windows keeps the full paths of its sources, since MSVC documents no option that maps them, so the verification of a Windows release reads no paths. The relocation map that `dsymutil` writes into each dSYM, `Contents/Resources/Relocations/<architecture>/<name>.yml`, names in its field `binary-path` the binary that Xcode handed `dsymutil` by its full path in the build folder of the product. Xcode hands `dsymutil` that path, and neither the settings of Xcode nor the options of `dsymutil` map it, so the verification reads every other file of the dSYMs, whose debug information names only the mapped folders. The Swift module of the app, which the linker embeds into the section `__swift_ast` of the dSYM for the debugger, keeps two records of the bridging header, `IMPORTED_HEADER` with its full path in the generated project and `IMPORTED_HEADER_CONTENTS` with its preprocessed contents, whose line markers name the headers of the engine in the derived data. The Swift compiler writes them for every module whose bridging header is a public import, with no map, and only a public import serves the Objective-C classes of the plugins that conform to the protocols of the engine, such as `HaylenPlugin`, so the verification leaves those two records out of the dSYMs and reads the rest.

### Store limits

Stores limit the size of an app. Those limits belong to the stores and never to the format, which serves releases of any size, and content beyond them goes on a content server.

- The App Store accepts iOS and tvOS apps of at most 4 GB uncompressed. An Apple release build warns when its release is larger.
- Google Play downloads a base module of at most 500 MB, which also carries the code and the native libraries of the app. On top of it come install-time asset packs of at most 1.5 GB each, all of them together at most 4 GB. A release build warns when its release is larger than the 4 GB.

So Android releases build shards that aim for 256 MiB. An Android release larger than 384 MiB moves its content shards into install-time asset packs, which the preparation writes into `asset-packs/` of the generated project. Each pack holds at most 1 GiB, filled with the shards in the order of their names. The two manifests and the shards of the app domain, the code of the app, stay in the base module. A shard holds at most twice its target and one record. The content tool builds a shard of a previous release that passes that again, such as one of a release built for another profile, so every shard fits its pack.

The generated `settings.gradle.kts` includes the packs, and the `assetPacks` of the app module name them. Google Play installs them with the app, and Android serves their files through the same assets as the base module. So the runtime reads the release from `app/`, whichever module holds a shard. The build of such a release makes the universal APK of the bundle with the asset packs, which `app run` installs on the device. The verification of a Release build fails when the built app lacks a shard of its release.

### Packs that stores deliver

The named packs of `content.delivery` become asset packs of Google Play when a plugin of the app delivers them. Such a plugin, such as one that brings Play Asset Delivery, gives the contribution `android.assetPacks` in its `plugin.json`:

- The preparation writes an asset pack for every named pack into `asset-packs/` of the generated project, with the shards of the pack at the root of its assets.
- The pack takes the name of the named pack, with every dash and dot as an underscore, and with `pack_` in front of a name that starts with a digit.
- Packs that the plugin lists in `fastFollow` deliver `fast-follow`, and the others `on-demand`.
- A pack larger than the 1.5 GB of a Play asset pack, two packs with the same Play name, or more than 100 asset packs in all stop the build.

Without such a plugin, the named packs stay for the content server. The build of such a release makes the bundle next to the APK. The command `app run`, and `app package` with the format `apks`, install it with bundletool in the local testing mode of Google Play, signed with the upload key of the app, so the library of Play delivers each pack on the device as the store would. The format `bundle` of `app package` copies the bundle for the upload to Google Play. The verification of the Release build fails when the bundle lacks a shard of a pack.

On iOS, Mac Catalyst, tvOS, visionOS and macOS the named packs become asset packs of Background Assets, which the App Store hosts. That happens when a plugin of the app, such as one that brings Background Assets, gives the contribution `apple.assetPacks` for the Apple platforms:

- A Release build packs each named pack with `xcrun ba-package` into `products/asset-packs/<pack>.aar` of the product, with the shards of the pack in a folder named after it.
- Packs that the plugin lists in `prefetch` download with the install and every update, and the others when the app asks for them.
- The developer uploads those archives to App Store Connect with the app.
- Only one plugin of the app may deliver packs, since the types `apple.assetPacks` and `android.assetPacks` take a single owner.

The plugin adds the downloader extension that Background Assets runs, the App Group of the app and its extension, and the keys of the `Info.plist` that hosting by Apple needs. The mock server of Xcode, `xcrun ba-serve`, serves the archives to a simulator or a device for testing, as the README of the plugin describes.

## Packages

```sh
haylen app package ~/apps/my-game --target windows --format installer
haylen app package ~/apps/my-game --target linux --format installer -o ~/releases/my-game
haylen app package ~/apps/my-game --target windows --format msix
haylen app package ~/apps/my-game --target android --format bundle
haylen app package ~/apps/my-game --target android --profile watch --format wear
haylen app package ~/apps/my-game --target android --format apks --option device=emulator-5554
```

The command `app package` builds an app in the Release configuration, verifies it and packages it in a format of the backend of its target, into `dist/` of the app folder, which its `.gitignore` keeps out of the repository, or into the folder of `-o`. The formats belong to the backends:

| Target | Format | Package |
| --- | --- | --- |
| `windows` | `installer` | `<executable>-<version>-setup.exe`, an Inno Setup installer that installs the app for the person or, with an administrator, for every user. Its folder and its shortcuts take the name of the app without the characters that no file name of Windows holds, such as a colon. It adds a shortcut in the Start menu, an optional one on the desktop, the option to run the app at the end, through the shell of Windows, which shows the prompt of an app that asks for the rights of an administrator, and an uninstaller in the settings of Windows. It speaks the language of Windows, in 33 languages that Inno Setup brings. The tooling installs the pinned Inno Setup into `.tools` on the first package. |
| `linux` | `installer` | `<executable>_<version>_<arch>.deb`, which installs into `/usr` and depends on the C library in the `minimumSystemVersion` of the app and on the packages of the other libraries that its files link, with GIO and the sound servers as recommendations and the packages that the [`systemLibrary`](../reference/plugin-json.md#libraries-of-linux) of its plugins name. And `<executable>-<version>-<arch>.AppImage`, one file that runs on any distribution without installing, with the AppImage tools that the tooling downloads into `.tools`. |
| `windows` | `msix` | `<executable>-<version>-<architecture>.msix`, the MSIX package that Windows installs with a double click and the Microsoft Store takes, as the next paragraphs describe. |
| `windows`, `linux` | `steam` | The depots and build scripts of SteamPipe, the upload system of Steam, as the next section describes. |
| `macos`, `catalyst` | `dmg` | `<name>-<version>.dmg`, the disk image from which a person copies the app into Applications, as [packages for Apple platforms](#packages-for-apple-platforms) describe. |
| `macos`, `catalyst` | `pkg` | `<name>-<version>-<target>.pkg`, the installer package of the Mac App Store. |
| `ios`, `tvos`, `visionos` | `ipa` | `<name>-<version>-<target>.ipa`, the archive of the app for the App Store, for testers or for a company. |
| `server` | `container` | The container image `<executable>:<version>` of a Linux server, which Docker builds from the `Dockerfile` of the project of the server, with the build folder of the image in `<executable>-container/`, as the [dedicated server guide](../network/dedicated-server.md#building-and-publishing-the-server) describes. |
| `android` | `bundle` | The Android App Bundle for the upload to Google Play, with its asset packs, for phones, tablets and Android TV, and the bundle `<identifier>-companion.aab` of the Wear OS app of a [companion](#companion-apps) next to it. |
| `android` | `wear`, `automotive` | The Android App Bundle of a build for watches or cars, which a build profile of that format builds, as [watches and cars](#watches-and-cars) describe. |
| `android` | `apks` | The APK set of a connected device, built from the bundle in the local testing mode of Google Play and installed on the device that the option `device` names. |

Inno Setup makes the Windows installer for several reasons. It is free, it has had regular releases for more than two decades, it compiles a script from the command line, which CPack writes, and it signs the installer and its uninstaller through the signing command it receives. MSI packages suit software that companies deploy to many machines, while an app for people needs a plain installer.

The MSIX package holds the installed app with the package manifest `AppxManifest.xml` and the logos of `resources/msix/` of the Windows project, which the `files` of the section `windows` of `haylen.json` replace like any file of the template. The backend completes the manifest with the identifier of the app as the name of the package, its version, its languages, its name, description and `company`, its executable, the architecture of the build, the oldest version of Windows of the app, an extension for every URL scheme of its plugins, which starts the app with `--link "%1"`, and an association for every type of file of its plugins, which starts it with `--file "%1"`, since the registry of an MSIX app is its own, so the packaged app receives links and files as the app of the installer does. Its publisher is the subject of the certificate that signs it, which the environment names with `HAYLEN_WINDOWS_CERTIFICATE` and `HAYLEN_WINDOWS_CERTIFICATE_PASSWORD` or with `HAYLEN_WINDOWS_CERTIFICATE_THUMBPRINT`, as for the installer, since Windows installs an MSIX package only when its publisher is the subject of its signature. The `makeappx` of the Windows SDK packs it on Windows, and `signing.cmake` of the project signs it with the time stamp of `HAYLEN_WINDOWS_TIMESTAMP_URL`.

The version of the package is `<major>.<minor>.<build>.0`, such as `1.2.45.0` for the build `45` of the version `1.2.3`, since the Microsoft Store keeps the fourth number for itself and gives people the package of the highest version, which the `build`, a number that grows with every upload, decides. The store also refuses a version whose first number is 0, so the format stops for a package without a certificate, which only the store takes, while the `version` is lower than `1.0.0`.

The Microsoft Store gives every app an identity, which the page of the product identity in the Partner Center shows, and signs the package itself. So an app for the store brings its own `AppxManifest.xml`, a copy of the template with that identity:

```json
{
    "platforms": {
        "windows": {
            "files": {"resources/msix/AppxManifest.xml": "windows/AppxManifest.xml"}
        }
    }
}
```

```xml
<Identity Name="12345HarborGames.SkyGarden" Publisher="CN=01234567-89AB-CDEF-0123-456789ABCDEF" Version="" ProcessorArchitecture="" />
```

The `Name` and the `Publisher` of that file win. Without a certificate in the environment, the package of a manifest that gives a `Publisher` stays unsigned, so only the store takes it, and one of a manifest without it stops with the variables to set. With a certificate of another publisher the format stops with both publishers named.

The `.deb` reaches Debian, Ubuntu and the distributions based on them through their package manager, which resolves the libraries of the system that the app links. The package names those libraries without a version, besides the C library, since the app builds against old ones, so it installs on a system older than the machine that packed it. The AppImage serves every other distribution with one file that needs no installation, no permission of the administrator and no runtime. Both start on every distribution with glibc 2.28 or newer, since the app builds against [the sysroot of Linux](build.md#the-sysroot-of-linux).

### Packages for Apple platforms

An Apple package holds the app that the command built and verified. Nothing compiles a second time, so what ships is what the verification read. A package of a Mac app holds the code of Apple silicon and of Intel Macs, which macOS still runs on, while `app build` and `app run` build only for the processor of this Mac. The option `--architecture` picks one of them.

```sh
haylen app package ~/apps/my-game --target macos --format dmg
haylen app package ~/apps/my-game --target macos --format pkg
haylen app package ~/apps/my-game --target ios --format ipa --option method=app-store-connect
```

The environment names what signs, and the command prints none of it:

| Variable | Value |
| --- | --- |
| `HAYLEN_APPLE_DEVELOPER_ID` | The name of the Developer ID identity in the keychain, such as `Developer ID Application: My Company (AB12CD34EF)`, for the format `dmg`. |
| `HAYLEN_APPLE_API_KEY` | The path of the private key of the App Store Connect API, `AuthKey_<key ID>.p8`. |
| `HAYLEN_APPLE_API_KEY_ID` | The key ID of that key. |
| `HAYLEN_APPLE_API_ISSUER` | The issuer ID of the team. |
| `HAYLEN_APPLE_TEAM` | The team, unless `platforms.apple.team` of `haylen.json` names it. |
| `HAYLEN_APPLE_PROVISIONING` | `existing` for a machine that signs only with the profiles and certificates it has, as [the Apple project](#the-apple-project) describes. |

| Format | What the command does |
| --- | --- |
| `dmg` | Signs every library and bundle inside the app and then the app with the identity and the hardened runtime, sends it to the notary of Apple, staples the ticket, makes the disk image with a link to `Applications`, and signs, notarizes and staples the image. The app then opens on every Mac without a warning, also without a connection. An answer of the notary that is no approval fails the command with the report of the notary. |
| `pkg` | Hands Xcode the app as an archive with its symbols, which exports the package for the Mac App Store and signs it with the certificates of the team. |
| `ipa` | Does the same for a device. The option `method` says where the app goes, and the command stops without it: `app-store-connect` for TestFlight and the App Store, `release-testing` for the registered devices of testers, `enterprise` for the devices of a company, or `debugging` for the registered devices of the team. |

With the API key Xcode signs in the cloud, and without it Xcode signs with the account that it knows on this Mac. Both may create profiles, app identifiers and certificates in the account of the team, unless `platforms.apple.provisioning` or the variable is `existing`, and then the key stays unused and Xcode signs with what this Mac has. No command uploads a package to a store.

Without an identity the format `dmg` packs the app as this Mac built it, signed ad hoc. The command warns, since other Macs refuse such an app until the person allows it in the settings of the system. The other two formats always need the team. An identity without the API key stops before the build, since macOS opens what the identity signs only once Apple notarized it.

### Build profiles

An app often ships different plugins in each channel of distribution: the SDK of a store only in the build of that store, the sandbox of the Mac App Store only in the build for it and an updater only in the build that people download from the site of the app. The section `profiles` of `haylen.json` names a build profile for each channel. A profile adds plugins to the `plugins` of the app, removes plugins of them, gives the values of their parameters and names the package formats it ships, as [the reference](../reference/haylen-json.md#profiles) lists.

```sh
haylen app package ~/apps/my-game --target windows --profile steam --option appId=480 --option depots=windows=481
haylen app package ~/apps/my-game --target windows --profile direct
haylen project inspect ~/apps/my-game --target windows --profile steam
```

Every command that builds, runs, packages or inspects an app takes `--profile`, and a command without it builds the app with its `plugins` alone. A profile works like a list of plugins of its own:

- The package of a profile carries a copy of `haylen.json` with the plugins of the profile and without `profiles`, which the tooling writes into the build folder of the app, so the engine plays the plugins of the profile alone.
- Each profile builds in a folder of its own, `<target>-<profile>-<configuration>` in the build folder of the app, so switching between profiles builds nothing again, and `haylen-preparation.json` records the profile of the project.
- `haylen app package` with a profile and no `--format` makes every format of the `formats` of the profile, and `--format` names one of them.
- `haylen project inspect` shows the profile and, for every plugin, whether `plugins` lists it, the profile adds it or the profile gives its parameters.
- A Debug and a Release build of one profile declare the same, as every pair of configurations does.

A mistake in any profile, such as a plugin that it removes and that `plugins` does not list, stops every command, so a profile that a build rarely takes never breaks at the last moment.

### Steam

```sh
haylen app package ~/apps/my-game --target windows --format steam --option appId=480 --option depots=windows=481 --option depots=forest=482
```

The format `steam` lays a Release build of a Windows or Linux app out for SteamPipe. Steam installs the app with its release, so the app needs no content server. Its options are `--option` pairs:

| Option | Meaning |
| --- | --- |
| `appId` | The numeric ID of the app on Steam. |
| `depots` | The ID of a depot from Steamworks as `<name>=<id>`, which repeats: the platform is one name, and each pack of the app is another. |
| `branch` | The beta branch that the build goes live on, such as `beta`. Without it, the build waits in Steamworks to be set live. |

| Folder | What it holds |
| --- | --- |
| `content/<platform>/` | The depot of the app: the installed Windows or Linux app with its release. It holds every shard of the release except those of the [packs](../content/content.md#delivery) of the app, or only the shards that its required content needs when `haylen.json` names a content server. |
| `content/<pack>/` | The depot of each pack. Its shards install into `packs/` next to the executable, in `lib/<executable>/` on Linux, where the runtime finds them. A player who does not own a pack, such as an expansion sold apart, never receives its depot. Its assets stay unavailable, and `assets.loadAsync` of one fails with `storeAssetUnavailable`, which an app shows as content to buy. |
| `scripts/` | The build scripts of `steamcmd`: `app-build.vdf` with the app ID, a description of the app and its version, and the branch, and one `depot-build-<id>.vdf` per depot that maps its whole folder. |

The depots of each platform are staged on that platform, such as in one job of continuous integration per platform. Steam compares each depot with the build before it, file by file. A release keeps every unchanged shard byte for byte under the same name, so an update of a few assets uploads and downloads only the shards that changed and the two manifests. A machine without the release before it in its build folder, such as continuous integration, downloads the depots of the live build first, with `steamcmd +login <account> +app_update <app id> validate +quit` or the command `download_depot` of the Steam console, and names that folder with `--previous-release` of `app package`, which finds the release and the shards of its packs in it.

The command `steamcmd +login <account> +run_app_build <output>/scripts/app-build.vdf +quit` uploads the build. The Steamworks API of the app itself, such as achievements and the ownership of packs, is a native library that the app calls through `haylen.native`, as [native libraries](#native-libraries) describe.

## Privacy manifest

Apps for Apple platforms declare the APIs with required reasons that their code calls. The engine is part of that code, since `Haylen.xcframework` is a static library. The file `engine/platform/apple/PrivacyInfo.xcprivacy` holds the declarations of the engine, which the Apple SDK carries next to its frameworks.

The Apple backend writes `PrivacyInfo.xcprivacy` of the generated project from three sources: the manifest of the engine, the `apple.privacy` contributions of the plugins and the `privacy` key of the `apple` section of `haylen.json`. The reasons of every API type join into one entry of that type, as the App Store expects. The tracking domains and the collected data types gain the items they lack, and two owners that disagree on tracking stop the preparation with both named.

The undefined symbols of `libhaylen.a` show which of those APIs the engine and its dependencies reach:

| Category | Reason | Callers |
| --- | --- | --- |
| File timestamp, `NSPrivacyAccessedAPICategoryFileTimestamp` | `C617.1`: the metadata of files inside the container of the app. | `stat`, `fstat` and `lstat` from the file layer of libuv, whose modification time Varn's `fs.stat` reports, and from Poco, OpenSSL, libzip, pugixml, miniaudio, SDL, the log backend and the content store of the engine. |
| System boot time, `NSPrivacyAccessedAPICategorySystemBootTime` | `35F9.1`: time between events of the app and timers. | `mach_absolute_time` from the clock of SDL, the timers of libuv and the audio of miniaudio. |
| Disk space, `NSPrivacyAccessedAPICategoryDiskSpace` | `E174.1`: whether there is room to write files. | `statfs` from the file systems of libuv and Poco, which report the free space of a disk. |

The engine reads no user defaults, no active keyboards and no system boot time through `systemUptime`. An app that uses these APIs for other reasons adds them in `platforms.apple.privacy`, such as the file timestamps of documents that the person picks with a dialog, `3B52.1`.

## Native libraries

The `native` section of `haylen.json` lists the native libraries that an app ships, by the name that `native.load` takes. Each one is prebuilt files for each platform, or a CMake project that the backend of each platform it lists builds. The [native code guide](../platform/native.md#packaging-libraries-with-an-app) describes the section. A plugin lists its own libraries with the same keys in the [`native`](../reference/plugin-json.md#native-libraries) of its `plugin.json`, which the backends build and place in the same way, and no two libraries of an app and its plugins share a name. A library ships only to the platforms it names, so a library for iPhones and iPads that also serves Mac Catalyst and visionOS lists `catalyst` and `visionos` too.

```json
{
    "native": {
        "steam_api": {"files": {"macos": "native/macos/libsteam_api.dylib", "windows": "native/windows/steam_api64.dll", "linux": "native/linux/libsteam_api.so"}},
        "my-glue": {"cmake": "native/glue", "platforms": ["macos", "ios", "android", "windows", "linux"]}
    }
}
```

A CMake library builds against the CMake package of the SDK of the target, whose target `haylen::native` gives it the headers of the engine and nlohmann/json:

| Platform | Place |
| --- | --- |
| The player | The folder in `build/native/` of the product, which the player searches first through `--native`. |
| macOS, Mac Catalyst | The backend builds a CMake library for every architecture of the product and joins them with `lipo`, or takes the file or the slice of an `.xcframework`, and the app embeds it in `Contents/Frameworks`, signed with the identity of the app. |
| iOS, tvOS, visionOS | The same, into `Frameworks`, where a dynamic library becomes a framework with its own `Info.plist`. A static library links into the app, and `HaylenAppNativeLibraries.cpp` keeps and adds the symbols that the entry lists. |
| Android | Prebuilt files go into `app/src/main/jniLibs/<abi>/`, and the external native build of Gradle builds a CMake library for every ABI. |
| Windows | The folder of the native libraries of the product, which the project installs next to the executable. |
| Linux | The same, installed into `lib/` next to the executable, whose `RUNPATH` is `$ORIGIN:$ORIGIN/lib`. |
| Web | Nothing, because the browser loads no native libraries. |

## Engine parts

The engine part of a plugin is a plugin of the [plugin contract](../core/plugins.md) that every app of the plugin links in, which the [`engine` part](../reference/plugin-json.md#parts) of its `plugin.json` names with the folder of its CMake project and its entry, `haylen_plugin_` followed by the id of the plugin with underscores. The backend of every target writes `HaylenAppPlugins.cpp`, which defines `haylen::core::AppPlugins::getEntries` with the id, the entry and the scope of every engine part in load order, with the services that the `engine.choose` of the app gives a part of the process scope, and an app without engine parts lists none. The same file defines `haylen::core::AppPlugins::getBuiltIns` with the [optional built-in plugins](../core/plugins.md#optional-built-in-plugins) that the `engine.remove` of the app keeps and, for an app that runs Lua, `haylen::lua::AppModules::getEntries` with their Lua modules, so the link of the app takes only the code of those plugins from the SDK. Every engine of the app adds those plugins after the built-ins, so the `engine` section of `haylen.json` removes them or chooses their services like any plugin.

| Target | How the app takes the engine parts |
| --- | --- |
| The player | The backend builds the target `haylen-plugin-<id>` of each part as a shared library into `build/plugins/` of the product, with the list `haylen-plugins.json`, `{"plugins": [{"id", "library", "entry", "scope", "chooses", "parameters"}]}` with an item for each entry of a library, which is empty for an app without engine parts and which the player loads through `--plugins`. A library that a part opens while the app runs, such as the one of an SDK, comes into the same folder through a [`buildStep`](extensions.md) of the plugin, which gets the folder as `libraries`, for a part from source and for a prebuilt one alike. The result of `app build --target player` names the player, the folder of the native libraries and the list in its `auxiliary`, in that order. |
| Apple platforms | The backend builds the target as a static library for every architecture of the product, joins the static libraries that the part links with it, joins the architectures with `lipo` and links the library into the app, which compiles `HaylenAppPlugins.cpp`. |
| Android, the web, Windows and Linux | The CMake project of the app adds the CMake project of each part with `BUILD_SHARED_LIBS` off and links its target into `haylen-app`, the runtime of the page or the executable, next to `HaylenAppPlugins.cpp`. |

```json
"parts": {
    "lua": {},
    "engine": {"cmake": "engine", "entry": "haylen_plugin_camera_scanner"}
}
```

### Prebuilt engine parts

A plugin that ships without its source names the folder of its prebuilt binaries in `prebuilt` instead of `cmake`. The command [`haylen plugin package`](../reference/commands.md#plugin-package) writes that folder with `haylen-engine-part.json`, which records the version of the plugin contract that built the binaries, the id, version and entry of the plugin and one slice for each target, kind and set of architectures, with the SHA-256 of every file.

```json
"parts": {
    "lua": {},
    "engine": {"prebuilt": "engine", "entry": "haylen_plugin_camera_scanner"}
}
```

The preparation reads the slices of the target of every architecture and stops with a sentence that names the plugin when a slice is missing, when a slice runs only on a newer system than the app, when a file holds other bytes than its record, and when the binaries were built for another version of the plugin contract, with both versions. The entry of a binary reaches only the tables of the version it was built for, so a new engine needs binaries packaged with its SDK.

| Target | Kind | How the app takes the prebuilt part |
| --- | --- | --- |
| The player | Shared | The backend copies the shared library into `build/plugins/` of the product and lists it in `haylen-plugins.json`. |
| Apple platforms | Static | The app links the static library of the slice of its target, which holds every architecture of the slice. |
| Android, the web and Linux | Static | The CMake project of the app imports the static library of each architecture as the target `haylen-plugin-<id>`, which Android picks by `ANDROID_ABI`. |
| A web editor | Shared | The page hands the dynamic runtime of the web SDK the side module of the slice in `Module.haylen.pluginLibraries`, which the runtime loads before the app starts, or in the request `plugins` of the editor contract, which loads it for the next run, as [loading the engine parts of plugins](build.md#loading-the-engine-parts-of-plugins) describes. |
| Windows | Shared | The app links the import library of the DLL, and the DLL lies beside the executable with the native libraries. |

Every binary joins an app whose other libraries the plugin never sees, so the command builds each one in a form that keeps its symbols to itself and checks it before it writes it. It refuses a static library that holds LLVM bitcode, which only the compiler that wrote it links, so an engine part builds without link-time optimization. It refuses a binary that needs a C++ name of the engine or of Varn, which changes with every build of the engine, or a function of the Lua C API, since a prebuilt part reaches the engine and Lua only through the plugin contract.

| Target | Binary that the command builds |
| --- | --- |
| Apple platforms | `ld -r` joins the objects of each architecture, with those that they call of the static libraries that the part links, into one object that exports the entry alone, and `lipo` joins the architectures of the slice into one static library. |
| Android and Linux | `ld.lld -r` of the toolchain joins the objects, with those that they call of the static libraries that the part links, into one, and `llvm-objcopy` makes every symbol but the entry local. |
| The web | `wasm-ld -r` of Emscripten joins the objects, with those that they call of the static libraries that the part links, into one. No tool makes a symbol of a WebAssembly object local, so every global symbol besides the entry [carries the namespace of the plugin](#names-of-a-closed-part-on-the-web). Next to it, a side module of the same sources and libraries compiled as position-independent code, `libhaylen-plugin-<id>.so`, which exports the entry alone and imports only the functions of the C and C++ libraries that the dynamic runtime of the web SDK offers, which the command checks against the list of the SDK. |
| Windows and the player | A shared library that exports the entry alone, with the import library of a DLL, since the objects of Windows keep no local form of a global symbol. On Linux it holds the C++ library, whose symbols are visible, so the target `haylen::native` of the SDK links every shared library named `haylen-plugin-<id>` with a version script that keeps all but the entries local. |

#### Names of a closed part on the web

A page links the engine, the app and every plugin into one program, where two libraries that define one name clash or take the code of each other. So the command refuses an engine part for the web that brings a global symbol without the namespace of the plugin, its id with underscores and the ending `_plugin`, such as `camera_scanner_plugin`. It names the first one and how many more there are. The code of the part itself lives in that namespace already, as `haylen plugin new` writes it. A library that the part links brings its names along:

- A C library takes the prefix `camera_scanner_plugin_` in front of its names. A header of `#define` lines that every source of the library includes first does it without a change of the library: `target_compile_options(camera-codec PRIVATE "SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/codec-names.h")`.
- A C++ library goes into the namespace `camera_scanner_plugin`, which some libraries take as an option.

```c
// The file "codec-names.h" of the plugin "camera-scanner".
#define codec_open camera_scanner_plugin_codec_open
#define codec_read camera_scanner_plugin_codec_read
```

The code of the part that calls the library includes the same header. The other systems hide every name of a part by themselves and need none of this.

## The notices of an app

The engine links libraries of others, such as the one that shapes text and the one that steps 3D physics. Their licenses are free, and most of them ask for one thing in return: the text of the license goes with every copy of the program. So every app that the tooling builds carries those texts in its folder `licenses/`, in every configuration and for every target, and the developer has nothing to do for it.

The folder holds:

- `licenses/haylen/<id>.txt`, the license of Haylen and of each library, font and table of data that the app links from the engine. A library under the Mozilla Public License 2.0 says there where its source is and which patches of the engine it carries, as that license asks.
- `licenses/<name>.txt`, each notice that a plugin brings with the contribution [`license`](../reference/plugin-json.md#product-contributions).
- `licenses/haylen-licenses.json`, the list of them all, each with its `name`, its `license`, which is the SPDX name such as `MIT`, and its `file`.

An app carries only the licenses of what it links. A plugin that `engine.remove` of `haylen.json` leaves out leaves its licenses out too, and a C++ app without Lua carries no license of the Lua layer. The tools that run on the machine that builds never reach an app, so their licenses stay in the SDK.

| Target | Folder |
| --- | --- |
| macOS and Mac Catalyst | `Contents/Resources/licenses/` of the app. |
| iOS, iPadOS, tvOS and visionOS | `licenses/` of the app. |
| Android | `licenses/` of the assets. |
| Web | `licenses/` of the site, which a page downloads only when the app asks for it. |
| Windows and servers | `licenses/` next to the executable. |
| Linux | `lib/<executable>/licenses/`, next to the executable. |

A screen of credits shows them with [`system.licensesAsync`](../lua-api/system.md#systemlicensesasyncoptions) in Lua and `platform::System::readLicenses` in C++, which read the notices of the engine and of the plugins alike:

```lua
local async = require('async')
local system = require('haylen.system')

async.spawn(function()
    for _, entry in ipairs(system.licensesAsync():await() or {}) do
        print(entry.name .. ' comes under the license ' .. entry.license .. '.')
    end
end)
```

```cpp
engine.getSystem().readLicenses([](const haylen::core::Result<std::vector<haylen::platform::License>>& licenses) {
    if (!licenses.isOk()) {
        haylen::core::Log::warning("{}", licenses.getFailure().message);
        return;
    }

    for (const haylen::platform::License& entry : licenses.getValue()) {
        haylen::core::Log::info("{} comes under the license {}.", entry.name, entry.license);
    }
});
```

The texts come from the pinned sources of the libraries while the engine builds, and the [SDK](../reference/haylen-sdk-json.md) lists which library or optional plugin brings each one. A project that builds its app with `haylen_add_app` in a CMake project of its own, without `haylen app build`, copies the folder `share/haylen/licenses/` of the SDK next to its executable, as `licenses/`.

## Engine SDKs of each platform

Apps build against the engine SDK of their target, which `haylen sdk build` installs, and the [build guide](build.md#engine-sdks) describes what the SDK of each platform carries for apps.

## Templates

The tooling keeps two kinds of templates:

- The app templates of `templates/`, which `haylen app new` copies once into a new app: `templates/common` with `haylen.json`, the logo and the `.gitignore`, `.editorconfig` and `.clang-format` of an app repository, then `templates/lua` with `source/main.lua` or `templates/cpp` with `src/App.cpp`, whose files replace a common file of the same path. The application of `src/App.cpp` adds a plugin of the app, `app.uptime`, which hooks the update stage of the frame and offers the scene how long the app runs. The C++ layer also holds `haylen.fragment.json` with the keys that a C++ app adds to `haylen.json`, `kind` and `cpp`, which join the `haylen.json` of the common layer before its `plugins`. With `--dimension 3d`, the layers `templates/lua-3d` and `templates/cpp-3d` bring a first screen of 3D, a block that turns under a sky, in the place of the one of 2D, and the app loses the `engine` section of the common layer, which leaves 3D out. The layer `templates/lobby-server`, which `--starter lobby-server` adds over the Lua one, holds the `source/main.lua` of the [lobby server](../network/dedicated-server.md#a-lobby-server) of a game, an app without a local plugin. The template of plugins, `templates/plugin`, is what `haylen plugin new` copies, and `haylen app new` copies it too into the local plugin `app` of every new app.
- The backend templates, which live with their backend under `tools/haylen/platforms/<backend>/template/` and are inputs of every preparation: the Info.plist files, launch screens, asset catalogs, `main.m` and bridging header of the Apple apps, the Gradle project, asset pack module and native CMake project of Android, the page files of the web, and the CMake projects with their resources of Windows and Linux. An app replaces one of their files through `files`, and never edits them.

A new app holds no platform project. The command `app new` writes the name, the orientation and, when the command names them, the identifier and the category into `haylen.json`, gives the window the name as its title, creates the local plugin `app` in `plugins/app/`, whose Kotlin package is the identifier followed by `.app`, such as `com.example.game.app`, or `com.haylen.plugins.app` without an identifier, and, for `portrait`, turns the window and the design resolution upright. A C++ app also gets `"kind": "cpp"` and `"cpp": {"sources": ["src"]}`.

### The native code of the app

The native code of an app is the local plugin `app` in `plugins/app/`, which `haylen app new` creates from the template of plugins and lists in the `plugins` section of `haylen.json` as `"app": {}`, so the native code of an app reaches every platform the way the code of every [plugin](../platform/plugins.md) does. Both kinds of app ship a working call of the [platform bridge](../platform/platform-bridge.md) through it. The app sends a message to the method `app.echo`, the native code of the platform answers with the same message, and it sends the event `app.echoed` after each answer, whose count the app shows next to the answer.

| Platform | Handler |
| --- | --- |
| macOS, iOS, iPadOS, Mac Catalyst, tvOS, visionOS | Swift, in `plugins/app/apple/AppPlugin.swift`. |
| Android | Kotlin, in the library module of `plugins/app/android/`. |
| Web | JavaScript, in the web module `plugins/app/web/app.js`. |
| Windows, Linux and the desktop player | C++, in the engine part of `plugins/app/engine/`, which the app links in and the desktop player loads as a library. |

The Lua side is `Home:echo` of `source/main.lua`, which calls `echoAsync` of `require('app')` inside `haylen.spawn` and listens with `on('echoed', listener)`, both owned by the scene. The C++ side is `HomeScene::enter` of `src/App.cpp`, which calls `app.echo` with `Bridge::call` and listens to `app.echoed` with `Bridge::on`.

To replace the example with real code, change the methods and the events of the plugin in its Lua API, its `README.md` and the part of each platform, as the [plugin guide](../platform/plugins.md) describes. An app that needs no native code deletes `plugins/app/`, its entry in `plugins` and the call.

## Splash screens

The object `splash` of `haylen.json` sets the launch screen of every platform:

```json
{
    "splash": {"logo": "ui/splash.png", "background": "#FF101418", "darkBackground": "#FF000000", "duration": 1.5, "fadeOut": 0.4}
}
```

| Key | Default | Meaning |
| --- | --- | --- |
| `logo` | the Haylen symbol | An image relative to `content/`, in a format of each platform of the app: PNG, JPEG, SVG or PDF on Apple platforms, PNG, WebP or JPEG on Android and any format of the browser on the web. PNG works on every platform. |
| `background` | `clearColor` | A color as `#RRGGBB` or `#AARRGGBB`. By default the launch screen blends into the first frame of the app. |
| `darkBackground` | `background` | The background while the system uses dark colors, which the asset catalog of Apple platforms, the night resources of Android and the media query `prefers-color-scheme` of the web page pick. |
| `duration` | `0` | The least time in seconds that the launch screen stays from the launch of the app. It always stays until the app drew its first frame. |
| `fadeOut` | `0.25` | The seconds the launch screen takes to fade out into the app. |

The runtime ends the launch screen once the app drew its first complete frame and the `duration` passed since the runtime started. It ends it as the next frame starts, so the GPU had a whole frame to put the complete one on the screen. The platform then fades it out over `fadeOut` seconds. A frame is complete when it shows the app as it is meant to look: the first scene has loaded, or its loading view shows, every picture of the UI has arrived, or three seconds passed since the frames began to wait for one, and every GUI drew once before, so the code that places the world around the nodes of a GUI has their bounds. The error screen and the update screen of content are complete too. So the splash goes straight to the first real frame of the app, with no empty frame and no picture that pops in after it, besides one that takes longer, such as a picture of a slow network, which shows once it arrives. An app changes the rest through the `files` of its sections:

- The `LaunchScreen.storyboard` of the iOS and tvOS apps, which a storyboard of the app replaces through the `files` of the `ios` or `tvos` section.
- The theme `Theme.Haylen.Splash` that the generated Android manifest names, which a resource file of the app replaces through the `files` of the `android` section.
- The page and `loader.css` of the web site, through the `files` of the `web` section.

The [icon of the app](#the-icon-of-the-app) comes from the key `icon` of `haylen.json` on every platform.

| Platform | Launch screen |
| --- | --- |
| iOS, iPadOS, Mac Catalyst | `LaunchScreen.storyboard`: the image `splash-logo` centered in the view over the color `splash-background`, both from the asset catalog. Auto Layout keeps the logo square, at most 200 points and at most half of the view in each direction, so it fits every device, orientation and iPad window size. The system takes the launch screen away as soon as the window of the app shows. So `apple::Splash` covers the view of the app with the same storyboard, which `UILaunchStoryboardName` of the `Info.plist` names, until the runtime ends the splash and fades it out. The cover is a child of the root view controller and lies inside its view, because UIKit puts the view of the root view controller above every other view of the window when the window first shows. The logo is centered in the whole view rather than in the safe area, because the system lays its launch screen out with a safe area of its own, which differs from the one of the app on an iPad, so the logo keeps its place as the cover takes over. The app starts while its scene connects, so the window with the cover is in the first frame of the scene, which the system fades in over its launch screen with no frame in between, as the patch [`sdl-uikit-scene-launch.patch`](build.md#sdl-uikit-scene-launchpatch) describes. |
| tvOS | `LaunchScreen.storyboard` with the same layout and a logo of at most 360 points, kept over the view of the app the same way. |
| visionOS | None. The system opens the window of the app without a launch screen, so the splash of `haylen.json` does not show there. |
| Android | The SplashScreen API of `androidx.core:core-splashscreen`, with the theme `Theme.Haylen.Splash` of the manifest showing `haylen_splash_icon` over `haylen_splash_background`, then `Theme.Haylen`, whose window background has the same color. The system splash screen ends with the first frame of the activity window, while the Android runtime draws only once the activity resumed and its surface exists. So `HaylenSplash` covers the surface of the app from that first frame with a view of the same background and icon. It stays until the runtime ends the splash through `nativeFramePresented`, and then fades out over the seconds of `nativeFadeOut`. No black frame shows in between. The icon insets the logo so it fits the circle that Android masks it with, in every orientation, on phones, tablets and TVs. From Android 12 the system draws its splash screen in a window of its own before the process of the app starts, and that window keeps the status bar and the navigation bar of the system, because the system reads no setting of the app for them. The system splash screen decides which bars show until the window of the activity is added and takes the focus, and only then do the bars follow the activity, which hides the bars that `window.statusBar` and `window.navigationBar` hide as it sets up its window. So in a cold start the bars show over the system splash screen of an app that hides them, and they leave as the window of the activity takes over. They show for as long as the system takes to start the process and create the activity, which no setting of an app shortens. |
| Web | The page shows the logo over the background with the progress bar and its percentage, until the runtime ends the splash through `Module.haylen.onSplashEnded`, which fades it out. |
| macOS, Windows, Linux | None. The window opens hidden and shows with the first complete frame, so it never shows empty. X11 keeps nothing that the app drew into a hidden window and paints a window with its background as it shows it, so the window has the `background` of the splash as its background, which shows for the moment before the first frame reaches it. A Wayland session without X11 takes the frames of a window only once the window shows, so the window shows at once there and appears with the first frame the app draws. |

Each backend writes the splash into its generated project:

- The Apple backend writes the logo into the image set `splash-logo` of `Splash.xcassets`, and the background into its color set `splash-background`, with the dark background as its dark appearance. When the app names no logo, the image set holds the SVG of the Haylen symbol of the template, with its vector data preserved.
- The Android backend writes the background into the values resources of the app module and the dark background into its night resources, and copies the logo as `haylen_splash_logo`. These replace the defaults of the library, the Haylen symbol as a vector drawable over `#FF101418`. Android splash logos are PNG, WebP or JPEG images.
- The web backend copies the logo, or the Haylen symbol, next to the files of the page as `splash.<ext>`, and writes both backgrounds into `config.json`.

## Development mode

Development mode is [hot reload](../core/lua.md#hot-reload): the running app reloads the files saved in its folder. The runtime turns it on only when its command line asks for it. The command line of the runtime takes these options:

| Option | Meaning |
| --- | --- |
| `--dev` | Runs in development, watching the package folder. |
| `--dev-server <address>` | Runs in development and connects to the development server at that WebSocket address, which pushes the saved files. The player then takes the saved files from the server alone and watches no folder, so a save never reloads twice. |
| `--native <folder>` | Adds a folder that `native.load` searches before the folders of the platform. It may repeat. |
| `--plugins <file>` | Loads the libraries of the plugins of the app that the file lists, with the id, the library and the entry of each one, and adds their plugins to every engine, as [the plugins of the app](../core/plugins.md#plugins-of-the-app) describe. A release build ignores it with a warning, since it links its plugins in. |
| `--licenses <folder>` | Reads the [notices of the app](#the-notices-of-an-app) from that folder, which `haylen app run` writes for an app that plays in the player of the SDK, instead of the notices of the player. A release build ignores it with a warning, since it ships its own. |
| `--link <link>` | The link that opened the app. The process hands it to the instance of the app that runs already and ends, or plays the app with it, as [links on Windows and Linux](#links-on-windows-and-linux) describe. |
| `--file <path>` | The file that opened the app, which reaches it the way a link does, as [files that open the app](#files-that-open-the-app) describe. |
| `--graphics-api <name>` | The graphics API that the window tries first, such as `vulkan`, before the other APIs of the build. It replaces the `window.graphicsApis` of `haylen.json`, and the web page passes the API that its address names the same way. A name that is not a graphics API fails the app, whose error screen, log and page show the reason, and an API that the build lacks logs a warning. |
| The first argument that is not an option | The package to play, a folder or a zip. Without one, the runtime plays the package bundled with the app. A release build ignores it with a warning, since it plays only its own release. |
| `--` | Ends the options of the runtime. Every argument after it is a launch argument of the app, which [`haylen.launchArguments`](../lua-api/haylen.md#haylenlauncharguments) returns, such as `haylen --dev samples/tests -- --test PLG-016`. |

The headless player `haylen-headless` takes the same options and `--frames <count>`, the most frames that it plays before it fails, and refuses every other option, since only a person or a script starts it.

The other players ignore other options, with the value that follows an option of one dash, because systems add their own, such as the ones that Xcode passes to the macOS apps it launches. Android starts apps without a command line. So a debuggable Android app takes the address of the development server from the extra `dev.haylen.developmentServer` of the intent that launched it, and the variables of the development environment of its plugins from the extra `dev.haylen.environment`, a list of `NAME=value` strings that the activity sets in the environment of the process before the engine loads, and an app that is not debuggable never reads either. Every Android app takes its launch arguments from the extra `dev.haylen.arguments` of that intent, a list of strings, such as `adb shell am start -n <identifier>/dev.haylen.HaylenActivity --esa dev.haylen.arguments --test,PLG-016`, and a web page from each `?argument=` of its address. The extra `dev.haylen.graphicsApi` of the intent stands for `--graphics-api` in every Android app, such as `adb shell am start -n <identifier>/dev.haylen.HaylenActivity --es dev.haylen.graphicsApi openGlEs`. A `--graphics-api` among the launch arguments reaches the app alone, as everything after `--` does on the other platforms. A release build, which carries the bootstrap of its app, ignores `--dev` and `--dev-server` with a warning, since a protected release never runs in development. The development server of `haylen app run` reaches an Android app at the loopback address that `adb reverse` forwards, which belongs to the device itself and needs no permission, so the development session adds no permission to the app and asks the person for none.

Among the commands of the tooling, only these turn development on:

- `app run` in the Debug configuration, on any target, starts a development server and launches the app connected to it, or serves a web page that turns on development through `Module.haylen.development`.
- `app serve` serves the package of a Lua app with a development server to players on other devices of the local network, which download it and play it with [`haylen.launch`](../lua-api/haylen.md#haylenlaunchpath-options) and its option `developmentServer`. An app that draws in 3D draws there with the [shaders of 3D of the app that launches it](../platform/embedded-apps.md#the-shaders-of-3d), since the served package holds none.

So apps launched by hand, shipped apps, the sites that `app build` makes and the Release configuration never run in development mode.

### The development server

The development server of a run listens on the port of `--port`, 8000 by default or the next free one, at `/haylen/development`, and the app connects with a random token of the run, without which the server refuses it. A web page reaches it on the same port as the site, through the token that the site server adds to the `config.json` it answers, while the file of the site stays as the build wrote it, the same in Debug and Release. A browser keeps the data of a page for its address with the port, so an app that plays on another port does not see what it saved on the first one. An app that goes on after its run ended, such as on a phone, writes one warning that the development server is out of reach and keeps playing without new files. Every run makes a token of its own, so start the app again with the new run. The server works like this:

- It scans the package of the app and the folders of its plugins twice a second with the rules of the player. The app tells it which files under `source/` hold its code, such as the Lua files, as it connects. The server leaves out every other file under `source/`, hidden files and backup files, and waits for the next scan with files that are still being written, or that an editor took away to write them again.
- It compiles the shaders whose sources changed, encodes the images that changed into their textures, as the profiles of `textures` ask, which [encoding textures](../graphics/rendering.md#encoding-textures) explains, converts the [models of other formats](../3d/models.md#models-of-other-formats) that changed into GLB files, and prepares the models that changed, as the profiles of `models` ask, which [preparing a model](../3d/models.md#preparing-a-model) explains.
- Its first scan does this for every asset, so a file that you save while the app builds is not lost. A file that you save while the server compiles or prepares it runs again in the next scan, and the app keeps the version before it until the new one is whole.
- It reads the plugins of `haylen.json` again when the file changes. While a plugin that it lists is missing, the server says so once and looks for it in every scan, so the folder of the plugin may arrive later.
- It sends every batch of saved files to every connected app as one JSON message, followed by the bytes of each file. An app reloads them in place, and the terminal prints what each app did, such as `The app reloaded "source/scenes/level.lua" in 4 ms.`
- It writes the [material graphs](../3d/material-graphs.md#graphs-that-an-app-builds) that an app saves into `content/shaders/` of the folder of the app, compiles them, sends the packages to every app and then answers the app that saved. It writes no other file for an app.
- An app that connects or reconnects later gets the files that changed since the package that its build shipped, so it always plays the files on disk.
- An app that stops taking files, such as one on a phone that sleeps, holds up neither the terminal nor the other apps. After half a minute without taking anything, the next file or key makes the server let go of its connection and say so, and the app gets every change once it connects again.
- A file that the machine does not let the server read for a moment, such as one that an editor on Windows still holds, shows an error once and reaches the app as soon as the server can read it. Every other file goes on in the meantime.
- A file larger than 16 MiB stays out, with an error that names it. A shader that fails to compile prints its error in the terminal and in the apps, which keep the last good shader. A model that does not convert prints its error in the terminal, and the apps keep the last one that converted.
- It listens on the port of `--debugger-port`, 4711 by default or the next free one, for one editor that attaches its debugger, and carries the messages of the Debug Adapter Protocol between the editor and the app that connected last, as [Debugger](debugger.md) explains.
- It writes its address and the token of the run into a file of its own in the folder `runs` of the build folder of the app, readable by its owner alone, through which `app capture` of another terminal reaches it, and removes it when the run ends. So two runs of one app, such as one on this machine and one on a phone, never mix.

| Target | How the app reaches the server |
| --- | --- |
| `android` | `adb reverse` forwards the port of the device, emulator or phone to this machine, so the app connects to `127.0.0.1`. The address travels as the extra `dev.haylen.developmentServer` of the launch intent, and the forward goes away when the run ends. |
| `player`, `macos`, `catalyst`, the simulators, `windows`, `linux` | The simulator and this machine share the loopback address of this machine. The address follows the arguments of `xcrun simctl launch` or of the executable. |
| `ios`, `tvos`, `visionos` | The device reaches this machine through the CoreDevice tunnel that `xcrun devicectl` keeps to it, over a cable or the network, whose address on the device `devicectl device info details` reports. So the server listens on the address of this machine on that tunnel, or on the one that `--host` names, and the app connects to it with the address that `xcrun devicectl device process launch` passes. The tunnel is no broadcast-capable network, so the connection needs no local network permission and no `NSLocalNetworkUsageDescription`, in Debug and Release alike. |

These launches start the player of macOS and the apps of Apple platforms with the environment variable `MTL_CAPTURE_ENABLED` set to 1, which turns on the frame capture of Metal for [GPU captures](../lua-api/debug.md#gpu-captures): a simulator takes it as `SIMCTL_CHILD_MTL_CAPTURE_ENABLED` and a device through `--environment-variables` of `xcrun devicectl`. Metal reads it as the process starts, so an app that Xcode launches takes the key `MetalCaptureEnabled` of its `Info.plist` instead.

An app that stops or restarts leaves the server, which says so and keeps serving the apps that connect next. The server stops when the run ends, such as when the app quits, the key `q` quits or Ctrl+C stops the streamed log.

## Web loader

The file `loader.js` runs when the page loads:

1. It creates `Module` with the canvas. The class `HaylenLoader` holds every step, and the splash is the `HaylenSplash` of the engine, which the page loads before the loader.
2. It reads `config.json`, which the web backend writes and which `index.html` preloads next to the style and the loader, together with `haylen-plugins.json` for the page side of the runtime. It holds the app name and identifier, whether `window.transparent` is set, the splash logo and backgrounds, the files of the protected release that download before the app starts, or `app.zip` in development, the WebAssembly encoding, the size of every download and, in a release, the [address of every file](#addresses-that-change-with-the-content). The element of the loader names it in `data-config`, so the page alone decides which build it opens.
3. It sets the title and the background of the splash, picks the light or the dark look of the splash, and downloads and decodes `splash.<ext>`, the logo of the app or the Haylen symbol, once for both the logo of the splash and the icon of the page of an app without an [`icon`](#the-icon-of-the-app). Only then does the content of the splash show, so its first paint already holds the logo. The runtime and the package start to download right behind the logo, with a lower priority, so the logo comes first and they lose no time to it. For a transparent app the page itself has no background, so whatever holds the page, such as the page of an editor that embeds it in a frame, shows through the transparent pixels of the canvas. Only the splash keeps the splash background.
4. It checks for WebAssembly and for WebGPU or WebGL2, and a browser with neither sees a message instead of a blank page. The runtime draws through WebGPU, or through WebGL2 where WebGPU does not start. Add `?graphicsApi=webGpu` or `?graphicsApi=webGl2` to the address to try one of them first, which the loader passes on as `Module.haylen.graphicsApi`. Add `?hosting=worker` to run the app in the [Worker mode](build.md#hosting-the-runtime), a dedicated worker that keeps the page answering whatever the scripts of the app do, which the loader passes on as `Module.haylen.hosting`. Those are the names that `graphics.apiName()` gives the two APIs. Any other name fails the app, and the page shows why.
5. It downloads the WebAssembly file with the manifests and the app domain of the protected release, or with `app.zip` in development, behind one progress bar with its percentage. Each download counts the bytes it streams against its `Content-Length`, or against the size in `config.json` when the length is missing or describes HTTP-encoded bytes. The browser compiles the module while it downloads, so little is left to do once the bar is full. The page keeps none of its bytes. A server that answers `haylen.wasm` with the type `application/wasm` lets the browser keep the compiled code for the next visit too. The loader decompresses the module when `wasmEncoding` is `"gzip"`. The bar also counts the content that the app needs before it starts, whose bytes `release.content` of `config.json` gives for each graphics API, since the page brings the shaders of one alone. So it goes on over that content while the runtime downloads it, and it is full once the app shows its first frame. Next to these it brings `haylen.js` and `haylen-plugins.json`, and the scripts of the worker in the Worker mode, into the cache of the browser, where the runtime finds them as it starts.
6. It hands the compiled module to the runtime as `Module.haylen.wasmModule`, which goes on to the worker in the Worker mode. It hands the release as `Module.haylen.release`, or the package as `Module.haylen.packageData` in development, names `haylen-plugins.json` as `Module.haylen.pluginList`, then loads `haylen.js`, or `haylen-page.js` in the Worker mode. The runtime opens the [content store](../content/content.md#the-web) of the app before it starts, and the content of the release streams from `app/` as the app needs it. A server that lets the browser keep these files sends each file of the page once.
7. The page side of the runtime reads `haylen-plugins.json` and imports the web module of every plugin as soon as its script runs, while the module still downloads and compiles. Before the app starts, it holds the start with a run dependency and starts the plugin class of each in load order, as the [plugin guide](../platform/plugins.md#web) describes. A plugin that fails to import or to start replaces the progress bar with its error, and the app does not start.
8. `Module.haylen.onSplashEnded` fades the splash out once the runtime ends it, and `Module.haylen.onStarted` tells the page that the app runs. `Module.haylen.onTurnDevice` shows the element `#turn` of `index.html` over the canvas, in the background and the colors of the splash, while a phone or a tablet holds the page in an orientation that the app does not take, and hides it as soon as the device turns or the person takes the button `#turn-play`, which [plays without turning](../platform/orientation.md#playing-without-turning). A page without `#turn` leaves the app as the browser holds it. `Module.haylen.onError` writes every error to the console. An error that happens before the app starts replaces the progress bar with the message and the Lua stack trace. Later errors show on the error screen of the runtime, besides the loss of every graphics API of the browser, for which the splash comes back with what to do. A runtime script that does not load, that an old browser cannot read or that stops as it runs shows the same way, with what to do. Every failure that the splash shows, from the loader, a plugin or the runtime, reaches the console as an error too, and the button `Try again` under it loads the page again.

The loader asks again for a file that did not arrive, since a phone loses its connection for a moment and a server may be busy. A connection that drops, a download that brings nothing for 30 seconds and the answers `408`, `425`, `429`, `500`, `502`, `503` and `504` start the download of that file again after 1, 2, 4 and 8 seconds, while the other downloads go on. The progress bar never goes back: it stays at the furthest place it reached until the file that starts over passes it. After the second try a line under the bar tells that the connection is slow and the app is still downloading, and it goes away once the file arrives. After the fifth try the splash says that the app did not finish downloading, names the file and shows the button. Any other answer, such as `404`, fails at once, since the server does not hold the file.

The loader and the runtime write each step of the start to the console as a debug message, which the console of a browser shows when its verbose messages are on. So the log of a page whose app never starts ends with the step it stopped at, such as a download that never ended. For example, a page that stops while the runtime downloads logs these lines:

```text
The page loads the configuration of the app.
The page loads the logo of the splash.
The page checks which graphics APIs the browser offers.
The page downloads the runtime and the files of the app.
```

Once the runtime loads, it names everything the start of the app waits for, such as the user data, the content store of a release and the description of the device, with a line when each wait ends, and the line `The runtime started the engine, which opens the graphics device of the app.` comes before the line of the engine that names the graphics API it draws through.

When `config.json` holds the `development` entry, which only the site server of a Debug run of `app run` adds as it answers the file, the loader sets `Module.haylen.development`, and the address of the development server with its token in `Module.haylen.developmentServer`. The entry also names the build of the site, a digest of its files, and the path of the stream of server-sent events that tells a page which build the run serves, which the loader follows. Once a native part of the app changed and the run built the site again, the server of the new build tells a page of the old build to load again, so the page reloads with the same address and plays the new build in development, as [the developer tools guide](developer-tools.md#native-changes-on-the-web) describes. The [build guide](build.md#page-setup) lists every field that a page sets and the whole [runtime API](build.md#runtime-api) with its [editor contract](build.md#the-editor-contract), whose request `loadZip` replaces the running app later.

### Changing the splash

The splash lives once in the engine, in `engine/platform/web/haylen-splash.css` and `haylen-splash.js`, which the web SDK installs next to the runtime and every site of the web backend carries next to its page. The default shell of `haylen_add_app` loads the same two files, so a CMake project and a site of the backend show the same splash with the same variables. The class `HaylenSplash` follows the elements of the page by their ids, and its methods `show`, `progress`, `tell`, `fail` and `hide` show the content of the splash, draw the progress, show a line while the start goes on, show a failure with the button that tries again and fade the splash out, while `turn` shows the turn screen and `setBackground` takes the background of `haylen.json`.

The splash is the element `#splash` of `index.html`: the logo, a thin progress bar, the loading text with the percentage under it and, when the app cannot start, the message of the failure and the button that loads the page again. It stays centered in the page in every browser, since it covers the page and centers its content with a flexible box.

The logo is optional. A page whose `index.html` has no `#splash-logo` shows the bar, the loading text and the percentage alone, centered with no empty room above them, and the loader still gives the page of an app without an `icon` the logo of `config.json` as its icon. For example, this splash has no logo:

```html
<div id="splash" class="starting">
    <div id="splash-progress" role="progressbar" aria-label="Loading" aria-valuemin="0" aria-valuemax="100" aria-valuenow="0">
        <div id="splash-bar"></div>
    </div>
    <p id="splash-caption" aria-hidden="true"><span>Loading</span><span id="splash-percent">0%</span></p>
    <p id="splash-status" hidden></p>
    <button id="splash-retry" type="button" hidden>Try again</button>
    <pre id="splash-details" hidden></pre>
</div>
```

Every value that an app usually changes is a variable of `haylen-splash.css`, which gives each one its value. The page loads `loader.css` after it, which holds only the variables that the app changes, none in the template, so an app gives its own `loader.css` through `platforms.web.files`. The first block of `haylen-splash.css` holds the values over a dark splash background, and the block of `#splash.light, #turn.light` holds the colors over a light one. The splash adds the class `light` when the relative luminance of the splash background of `haylen.json` passes one half, and checks again when the system switches between light and dark colors. So the text and the bar always stand out from the background.

| Variable | Meaning |
| --- | --- |
| `--splash-background` | The background of the splash, the turn screen and the page, which the loader takes from `haylen.json`. |
| `--splash-logo-size` | The width and height of the logo, which keeps its proportions inside them. |
| `--splash-bar-width`, `--splash-bar-height` | The size of the progress bar, whose ends are round. |
| `--splash-gap` | The space between the logo, the bar and the failure message. The loading text and the percentage sit closer to the bar, at half of it. |
| `--splash-font` | The font of the loading text, the percentage and the failure message. |
| `--splash-text` | The color of the loading text and the percentage. |
| `--splash-track`, `--splash-bar` | The colors of the empty and the filled part of the bar. |
| `--splash-failed` | The color of the failure message. |
| `--splash-details-background`, `--splash-details-text` | The colors of the box with the details of a failure, such as the Lua stack trace. |

For example, an app with its brand color on the bar and a larger logo gives a `loader.css` with only the variables it changes:

```css
:root {
    --splash-logo-size: min(50vmin, 280px);
    --splash-bar: #5b42f3;
}

#splash.light {
    --splash-bar: #5b42f3;
}
```

A deeper change, such as another layout, adds rules of its own to `loader.css` and gives its own `index.html` through `files`, which keeps the mark `{{HEAD}}` in its head, before any script, where the tooling puts the policy, the manifest and the import map, and the mark `{{SCRIPTS}}` where the tooling loads the splash and the loader. The splash needs only the ids `splash`, `splash-progress`, `splash-bar`, `splash-percent`, `splash-status` and `splash-details`, `splash-logo` when the splash shows a logo, and `splash-retry`, a button that shows with a failure and loads the page again. It removes the class `starting`, which hides the content of `#splash` until the basic files arrived, and sets the classes `light`, `failed` and `hidden` on `#splash` and `indeterminate` on `#splash-progress` while the size of a download is unknown.

### What the page takes from the browser

The page of an app belongs to the app, as the screen of a native app does, so a tap, a drag or a pinch reaches the app and never moves, zooms or selects the page. Browsers give a page gestures of their own, and Safari on iOS ignores the `user-scalable=no` of the viewport tag, so the style `haylen-splash.css` and the class `HaylenSplash`, which both pages load, take them away:

| Gesture of the browser | What takes it away | Why |
| --- | --- | --- |
| Zoom by a double tap | `touch-action: none` on every element. | Safari zooms over any element whose own `touch-action` lets it, whatever its ancestors say. |
| Zoom by a pinch | `touch-action: none`, and the page cancels the `gesturestart`, `gesturechange` and `gestureend` events of Safari. | Safari zooms on a pinch whatever the `touch-action` of the page. |
| Selection of text and the callout of a long press | `user-select: none` and `-webkit-touch-callout: none` on the page. | A long press of a game would select the page and open the menu of the selection. |
| The menu of a right click or a long press | The page cancels `contextmenu`. | The right button and a long press belong to the app. |
| The highlight of a tap | `-webkit-tap-highlight-color: transparent`. | Safari and Chrome on Android tint the element that a finger taps. |
| Pull to refresh and the bounce of the page | `overscroll-behavior: none` and a page that never scrolls. | A drag down would reload the app, and a drag past an edge would move the whole page. |
| The swipe from the left edge that goes back | The page cancels `touchstart` on the canvas. | A thumb on a stick at the left edge would leave the app. |
| Drag of an image | `-webkit-user-drag: none` and the page cancels `dragstart`. | A drag that starts on the logo of the splash would lift a copy of it. |

The text fields of the page keep what a person needs: the hidden fields of the [text input](../ui/text-input.md) take what the person types and pastes, and the details of a failure that keeps the app from starting scroll and select, so the person copies them with the menu of the browser. A style of an app or of a plugin that sets `touch-action`, `user-select` or `-webkit-touch-callout` on its own elements, such as a list of a plugin that scrolls, keeps its value there, since the rules of the page are the most general ones.

### The keys of the browser

The app hears every key while its page has the keyboard, and the arrows, the space bar and the other keys that would move the page do nothing else. These keys stay with the browser and never reach the app, so a person can always reload, zoom and inspect the page:

| Key | What the browser does with it |
| --- | --- |
| F5, or Control or Command with R | Loads the page again. |
| Control or Command with plus, minus or 0 | Zooms the page. |
| Control or Command with L | Goes to the address bar. |
| F12, or Control with Shift, or Command with Option, and I, J or C | Opens the developer tools. |

A game that needs one of them for itself takes them all:

```json
{
    "platforms": {
        "web": {"takeBrowserKeys": true}
    }
}
```

## Platform support

| Platform | Status | How it runs |
| --- | --- | --- |
| macOS | Supported | macOS 14.0 and later, the first release with the display link of a screen on the run loop, which plays the frames of the app, as [Haylen.xcframework](build.md#haylenxcframework) explains. The `player` target in development, or the `macos` target of the Apple backend. |
| Windows, Linux | Supported | Windows 10 version 1903 and later, the first that applies the UTF-8 code page of the application manifest, through which the engine reads its command line. Linux with X11, or with Wayland, where the window keeps the place and the level that the compositor gives it, and glibc 2.28 or later, whatever machine built the app. The `player` target in development, or the `windows` and `linux` targets of the desktop backend. CI builds and tests on those hosts. The application manifest of the engine, which the player and every Windows app embed, declares Windows 10 and 11. Direct3D 12 and Direct3D 11 need a GPU of feature level 11_0 or later with a driver of the display driver model WDDM 2.0 or later, and a GPU with an older driver draws through Vulkan or OpenGL where its driver has them. Linux apps load GIO at run time for the theme, and run without it, as [`haylen.system`](../lua-api/system.md#platforms) describes. |
| iOS, iPadOS | Supported | iOS and iPadOS 16.3 and later, on iPhone and iPad, with every orientation of `haylen.json` and every iPad window size. The fold of the foldable iPhone needs iOS 27.1 or later on the device, whose UIKit reports the hinge and the reserved regions. |
| Mac Catalyst | Supported | macOS 13.3 and later. The iPad app on the Mac, whose window opens at the size of `haylen.json` in the points of the Mac, where macOS places it. As on an iPad with a mouse or a trackpad, the pointer position comes from a hover gesture on the view of the app, and the buttons and the scrolls of a pointer that the window does not lock come from UIKit, which reports the clicks and scrolls of every source, such as a mouse, a trackpad, Voice Control, Switch Control, remote control and UI tests. A locked pointer reports its buttons, wheel and movement through `GCMouse`, since UIKit reports no locked pointer. The keys of the keyboard come from the presses of UIKit, as on iOS and tvOS, which carry the keys of every source too. Typed text comes from the native field of the [text input](../ui/text-input.md) of the runtime. |
| tvOS | Supported | tvOS 16.3 and later, on Apple TV and its simulator, with the Siri Remote and game controllers. |
| visionOS | Supported | visionOS 1.0 and later, on Apple Vision Pro and its simulator, which builds with the visionOS slices of `Haylen.xcframework` and draws through Metal in a window of the shared space. Scripts see the app as an iOS app, `haylen.platform` is `'ios'`, and the app takes the native libraries and the plugins that list `visionos`. The window has no orientation, status bar or launch screen, and the keyboard floats apart from it. An app whose `xr.modes` names an immersive mode runs from visionOS 26, whose scenes host the [immersive spaces](../xr/visionos.md) of its sessions. The GPU tests and the whole test project passed on the Apple Vision Pro simulator of visionOS 27, the immersive spaces have not run on it yet, and no physical Apple Vision Pro ran it. |
| watchOS | Not possible | The watchOS 27 SDK has no Metal, MetalKit, GameController or AudioToolbox, which the renderer, the input and the audio of the engine need. |
| Android | Supported | Phones, tablets and Android TV from one APK, on arm64-v8a, armeabi-v7a and x86_64, Android 8.1 (API 27) and later. The watches of Wear OS and the cars of Android Automotive OS run builds of their own, as [watches and cars](#watches-and-cars) describe. |
| Web | Supported | Desktop and mobile browsers with WebGPU or WebGL2 and the exception handling and SIMD instructions of WebAssembly, which Chrome 95, Firefox 100 and Safari 16.4 all have, since Lua unwinds its errors and yields through exceptions and every target of the web build, apps included, compiles with SIMD. Sound needs `AudioWorklet`, which browsers offer only to pages served over https or from localhost, and apps on other pages run without sound. |
| x64 processors | Supported | x86-64-v2 and later, the processors that run SSE4.2 and POPCNT, which every x64 processor made since 2011 runs, on Windows, Linux, the Intel Macs of macOS, the x86_64 slices of the Apple simulators and the `x86_64` ABI of Android. Libraries that pick their SIMD instructions when they compile use them, such as Jolt Physics, the backend of 3D physics, so every x64 target of the engine and its dependencies, and app code through the engine target, compiles with `-msse4.2 -mpopcnt`, which gives the inline functions that the objects of a program share one code, while MSVC compiles the intrinsics of those instructions without a flag of its own. The entry points of Windows and Linux, the desktop player, the apps and `haylen-headless`, check CPUID as their first statement and stop with a sentence that names the instructions the processor lacks, in a message box on Windows and on the standard error on Linux. The static initializers of the program run before that statement and compile with those instructions too, so on a processor without them a static initializer that the compiler gave one of them may stop the app before the check. Every Mac that runs macOS 14, the translation of Apple silicon and the `x86_64` ABI of Android run both instructions, so they check nothing. |
| Game consoles | Through a port | A console needs a [port](../platform/ports.md) that a developer with access to its SDK writes in a private repository, since those SDKs come under licenses that keep their code out of this repository. The repository holds the mechanism of ports and a test port that runs on a desktop, and no port of a console. |

The engine, its Linux SDK and the apps of Linux build with Clang 21 or newer, the Clang of Ubuntu 26.04 that continuous integration compiles with, and link with the lld of the same LLVM, the [one toolchain of Linux](build.md#the-toolchain-of-linux). No build of Linux falls back to GNU ld, since lld is the linker that reads the intermediate code of thin LTO. GCC compiles the engine only in [the check of GCC](testing.md#the-check-of-gcc), which catches the warnings that only GCC raises.

The engine and the apps of Apple platforms build with Xcode 27.1 or later, the first whose SDKs declare the hinge, the reserved regions and the scene accessory of external displays that the engine uses. Continuous integration selects the newest Xcode of its image by its exact version in `.github/actions/build-environment`, and a job stops with a sentence that names the version when the image lacks it.

Each platform draws through the graphics APIs of its build, in the order that the [RHI guide](../graphics/rhi.md#choosing-the-graphics-api) lists: Metal on Apple platforms, Direct3D 12, Direct3D 11, Vulkan and OpenGL on Windows, Vulkan and OpenGL on Linux, Vulkan and OpenGL ES on Android, and WebGPU and WebGL2 on the web. The same guide records where each device was [tested](../graphics/rhi.md#status-of-the-devices) and the limits of each API.

### 3D and XR

Every platform runs the 3D of the engine on the processor, its nodes, physics, animation and navigation, the same way. The 3D renderer draws on the modern tier or the portable tier of the [tiers](../3d/post-processing.md#tiers), which the graphics API that the app starts with picks, and the shader packages of 3D that every app carries hold the code of the graphics APIs of its platform, with the Metal libraries of its kind of device on Apple platforms. XR shows a session through the [runtimes](../xr/xr.md) of the platform: the runtime `inline`, which draws a session into the window, and the runtime `simulator` run everywhere, and the table lists the runtimes of headsets and of the world around the person. A runtime of a plugin, such as the augmented reality of the camera of a phone, adds what the table leaves out, as [XR in plugins](../xr/plugins.md) describes.

| Platform | 3D renderer | Runtimes of XR | Oldest versions |
| --- | --- | --- | --- |
| macOS | The modern tier on Metal. | None besides `inline` and `simulator`. | macOS 14.0, the oldest of the platform. |
| iOS, iPadOS, Mac Catalyst | The modern tier on Metal. | None besides `inline` and `simulator`. | iOS and iPadOS 16.3 and macOS 13.3, the oldest of the platform. |
| tvOS | The modern tier on Metal. | None besides `inline` and `simulator`. | tvOS 16.3, the oldest of the platform. |
| visionOS | The modern tier on Metal. | `compositorServices`, which shows `immersiveVr` and `immersiveAr` in an [immersive space](../xr/visionos.md) with the hands, the planes, the meshes and the anchors of ARKit. | visionOS 1.0 for 3D in the window, and visionOS 26 for an app whose `xr.modes` names an immersive mode, since its scenes host the immersive spaces of a UIKit app. |
| Windows | The modern tier on Direct3D 12, Direct3D 11, Vulkan and OpenGL. | `openXr`, for an app whose `xr.openXr` is `true`, through the OpenXR runtime of the software of the headset, with the [OpenXR](../xr/openxr.md) loader inside the app, so the installer adds nothing. | Windows 10 version 1903, a GPU of feature level 11_0 on Direct3D, Vulkan 1.1 or OpenGL 4.3, and a runtime of OpenXR 1.0 that binds the graphics API of the app. |
| Linux | The modern tier on Vulkan and OpenGL. | `openXr`, as on Windows, which binds OpenGL only through GLX on X11, so a window on Wayland draws its sessions through Vulkan. | Vulkan 1.1 or OpenGL 4.3, and a runtime of OpenXR 1.0. |
| Android | The modern tier on Vulkan and on OpenGL ES 3.1 where both stages read 4 storage buffers, and the portable tier on the other drivers of OpenGL ES 3.1 and on OpenGL ES 3.0. | `openXr`, as on Windows, which starts the app on a headset of Android XR as a panel or immersive, as `platforms.android.xrStart` says, while the same APK runs on phones and tablets without it. | Android 8.1 (API 27), Vulkan 1.1 or OpenGL ES 3.0, and on a headset a runtime of OpenXR 1.0, with `XR_EXT_spatial_container` for the immersive sessions of a panel. |
| Web | The modern tier on WebGPU and the portable tier on WebGL2. | `webXr`, through the [WebXR](../xr/webxr.md) API of the browser in a secure context, with `xr-spatial-tracking` in the permissions policy of the site, on WebGL2, and on WebGPU where the browser has `XRGPUBinding`. | The browsers of the platform, and WebXR in a browser that offers it on the device, such as the browser of a headset or Chrome on a phone of Android. |

The 3D of an app is one API with one result on every platform, and this table lists each part of it that depends on the platform:

| Part of 3D | Apple platforms | Windows | Linux | Android | Web |
| --- | --- | --- | --- | --- | --- |
| Nodes, animation, navigation, terrain and procedural solids | Yes | Yes | Yes | Yes | Yes |
| [Physics](../3d/physics.md) with the same result to the bit | Yes | Yes | Yes | Yes | Yes |
| Models of glTF, with Draco, meshoptimizer, KTX2 and WebP inside, and splats | Yes | Yes | Yes | Yes | Yes |
| Work off the frame thread, such as decoding, path finding and physics steps | Worker threads | Worker threads | Worker threads | Worker threads | The one thread of the page runs it. |
| Materials, models, lights, shadows, particles and environments on the GPU | Yes | Yes | Yes | Yes | Yes |
| [Global illumination of the screen](../3d/post-processing.md#global-illumination-of-the-screen) and [caustics](../3d/lighting.md#caustics) | Yes | Yes | Yes | On the modern tier | On WebGPU |
| [Culling of copies](../3d/performance.md#culling-on-the-gpu) on the GPU | Every Mac, and the A9 and later | Yes | Yes | On the modern tier | On WebGPU |
| [Videos on materials](../3d/models.md#videos-of-gltf) | Yes | Yes | With GStreamer and the plugins of the format | From Android 9 | Yes |
| Light above white on the [screen](../graphics/rhi.md#extended-range) | Yes | On Direct3D 12 and 11, and on Vulkan where the surface offers it | On Vulkan where the surface offers it | On Vulkan where the surface offers it | On WebGPU where the browser offers it |
| Pipelines kept for the [next start](../graphics/rhi.md#pipelines-that-outlive-the-run) | By the system | Yes | Yes | Yes | By the browser |

Where a cell names a limit, the image keeps every surface and the part runs another way or leaves its effect out, as the table [3D on each graphics API](../graphics/rhi.md#3d-on-each-graphics-api) of the RHI guide explains for each graphics API.
