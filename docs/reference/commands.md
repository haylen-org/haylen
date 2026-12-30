# ⌨️ Commands

This page is the reference of the command `haylen`: every command with its arguments, its options, its defaults and the result it prints with `--json`. The [build guide](../tools/build.md) explains how the command runs, its output and its logs, and the [distribution guide](../tools/distribution.md) explains targets, generated projects and what each platform ships.

## The command tree

```text
haylen doctor [--target]
haylen devices
haylen plugin add|update|remove|list|new|package|run|test
haylen project inspect
haylen sdk build|join|list
haylen app new|prepare|build|verify|run|test|check|package|sign|zip|serve|capture
haylen app bake boolean|collision|fracture|impostors|lightmaps|navmesh|vertex-animation
haylen app import|export
haylen serve [folder]
haylen content build|verify|inspect|diff|publish|compact|keys
haylen engine configure|build|test|bench|fuzz|coverage|format|tidy|contract|api|commits|clean|tools|consumers|deliverables
```

Every command also takes `--verbose`, `--json` and `--jobs`, and `haylen` alone takes `--version`. With `--json`, a command prints `{"ok": true, "result": {...}}` when it succeeds and `{"ok": false, "error": {...}}` when it fails, as [options of every command](../tools/build.md#options-of-every-command) describes. The sections below list the `result` of each command.

## Shared arguments

Most commands work on one app. They take the app folder, which holds `haylen.json`, as an optional first argument, and the current folder is the app otherwise. The commands of the `plugin` group that work on an app take it as their last argument, after the plugin.

The commands that resolve an app for a target share these options:

| Option | Meaning |
| --- | --- |
| `--target <name>` | The target, such as `ios-simulator`, `android` or `web`, which `haylen doctor` lists. Without it, a Lua app takes `player` and a C++ app takes the target of this machine: `macos`, `windows` or `linux`. |
| `--config Debug\|Release` | The configuration of the app, `Debug` by default and `Release` for `app package`. A Debug app ships its package as it is and plays in development. A Release app ships its protected release with its bootstrap. |
| `--engine-config Debug\|Release` | The configuration of the engine SDK that the app links, `Release` by default. A Debug SDK is for debugging the engine itself. |
| `--architecture <name>` | An architecture to build, such as `arm64` or `x86_64`. It repeats, and without it the `architectures` of the section of the platform in `haylen.json` apply, or else the default architectures of the target. An architecture outside those `architectures` stops with both owners named. |
| `--profile <name>` | The build profile of the `profiles` of `haylen.json`, such as `steam`, whose plugins, parameters and package formats the app takes, as [build profiles](../tools/distribution.md#build-profiles) describes. Each profile builds in a folder of its own. Without it the app takes the plugins of its `plugins` alone. `app zip` and `app serve` take it too. |

The targets of each backend, with their architectures and the systems they build on, are listed in [targets](../tools/distribution.md#targets).

## Apps

### app new

```sh
haylen app new <folder> [--kind lua|cpp] [--starter app|lobby-server] [--dimension 2d|3d] [--category <category>] [--name <name>] [--identifier <identifier>] [--orientation landscape|portrait|any]
```

Creates an app in a folder that does not exist or is empty: `haylen.json`, the logo under `content/`, the starter code, the local plugin `app` in `plugins/app/` with the native code of every platform, which the `plugins` of `haylen.json` lists, and the `.gitignore`, `.editorconfig` and `.clang-format` of an app. A Lua app starts with `source/main.lua`, and a C++ app with `src/App.cpp`, which `cpp.sources` names. The plugin `app` comes from the template of `haylen plugin new`, with the identifier of the app followed by `.app` as its Kotlin package, or `com.haylen.plugins.app` for an app without an identifier. The app holds no platform project.

| Option | Default |
| --- | --- |
| `--kind` | `lua`. The value `cpp` makes an app whose C++ code compiles against the engine SDK. |
| `--starter` | `app`, an app with a first screen and the local plugin `app`. The value `lobby-server` makes the [lobby server](../network/dedicated-server.md#a-lobby-server) where the players of a game meet, a Lua app without a plugin that `haylen app run <folder> --target server` runs. |
| `--dimension` | `2d`, an app whose `haylen.json` leaves the plugins of 3D out with `"engine": {"remove": ["haylen.gltf", "haylen.navigation3d"]}`. The value `3d` makes an app that draws in 3D and in 2D and starts with a scene of 3D. |
| `--category` | None, so the app names no category. The category that the stores and the app menus show the app in: `game`, `entertainment`, `education`, `productivity`, `utility`, `graphics`, `music`, `video`, `social` or `developer`, as [category](../tools/distribution.md#category) maps them. |
| `--name` | The display name, made from the folder name. |
| `--identifier` | None, so the app takes the identifier that the tooling generates for its folder until a Release build, a device or a store needs one of yours, as [identifier](../tools/distribution.md#identifier) describes. It is also the Java package of the app on Android, so no part of it may be a word that Java reserves, such as `new`. |
| `--orientation` | `landscape`. |

Result: `folder`, `name`, `identifier`, `kind` and `category`, where `identifier` and `category` are `null` when the command names none.

### app prepare

```sh
haylen app prepare [app] [--target] [--config] [--engine-config] [--architecture] [--profile <name>] [--previous-release <folder>]
```

Resolves the app for a target and generates its native project in the build folder of the app, without building it. When no installed SDK of the current engine sources holds an architecture of the target in the configuration of `--engine-config`, it first builds that SDK as `sdk build` does, in a step that says so. Inputs that did not change write nothing. A Release preparation builds the protected release of the app, which follows the release that `--previous-release` names, such as the release that shipped last, which continuous integration keeps, or else the last release of the build folder that the same identifier and keys signed, so unchanged content keeps its shards. The option takes `--config Release`.

Result: the prepared project, with `identity`, `backend`, `project` (the folder of the generated project), `changed` (whether a file changed) and `state`, the record of `haylen-preparation.json` with `generator`, `backend`, `backendVersion`, `template`, `sdk`, `profile`, `inputs`, `output` and `extra`.

### app build

```sh
haylen app build [app] [--target] [--config] [--engine-config] [--architecture] [--profile <name>] [--previous-release <folder>]
```

Prepares the project, builds it with the native tools of the target and verifies the product. The build of the app never compiles the engine. A target whose SDK is missing, was built from other engine sources or has another configuration gets its SDK first, as for `app prepare`, and an SDK that serves no app of the target, such as one that runs only on newer systems than the app, stops the command with the reason. The option `--previous-release` works as for `app prepare`. On a device of an Apple platform Xcode may create profiles, app identifiers and certificates in the account of the team, which the command says before it starts Xcode and [`platforms.apple.provisioning`](../tools/distribution.md#the-apple-project) turns off.

Result: `product` and `verification`. The product holds `identity`, `path`, `kind`, `components` (the `target`, `path` and `kind` of each architecture) and `auxiliary` (other files of the build, such as symbol files, and for the target `player` the player of the SDK, the folder of the native libraries of the app and the list of its engine parts, in that order). The verification holds `passed` and `checks`, each with `name`, `outcome` (`passed`, `warning` or `failed`), `detail` and `source`.

### app verify

```sh
haylen app verify [app] [--target] [--config] [--engine-config] [--architecture] [--profile <name>]
```

Examines the last build of the app for the target again, without building: the files it made, the architectures it serves, what the platform and the plugins need, and in Release everything that a release never holds. A failed check ends the command with the code 1.

Result: `product` and `verification`, as for `app build`.

### app run

```sh
haylen app run [app] [--target] [--config] [--engine-config] [--architecture] [--profile <name>] [--previous-release <folder>] [--device <identifier>] [--watch <identifier>] [--host <address>] [--port <port>] [--debugger-port <port>] [--with-server] [--server-port <port>] [--open] [-- <argument>...]
```

Checks that the backend of the target runs apps, then builds the SDK that the target lacks, as for `app prepare`, prepares, builds and verifies the app for the device that it plays on, such as the ABI of a connected Android device, unless `--architecture` names the architectures, printing each step, launches it and follows its log until it ends or the key `q` stops it. The option `--previous-release` works as for `app prepare`. A Debug app plays in development with hot reload and the debugger, and a Release app plays as it ships. While a Debug app plays, the command watches what the build compiles or packs into its native parts, every file of the folders of its plugins besides their `source`, `content` and `tooling`, the C++ sources of the app and its native libraries: once one changes, it prepares, builds and verifies the app again while the app goes on, then stops it and starts the new build with its development session on the same ports, and on the web it serves the site again, and every page of the run that is open loads again with the new build, at the same address and in development as before. A new build that fails shows its error, the app goes on as it runs, and the next save of such a file builds it again, while a first build that fails ends the command. While a Debug app plays, the development server also brings what the tooling makes from a source as soon as the source is saved, the shader packages of `content/shaders` and the GLB files of the [models of other formats](../3d/models.md#models-of-other-formats) into the import cache of the app, `imported/` of its build folder, the textures of the images of the profiles of `textures` and of OpenEXR images into `prepared/<platform>/` beside it, and the files that the importers and processors of the tool extensions of the plugins write for the target, such as the GLB file of a model, into `processed/` of the folder of the product, and sends them to the app, so no command imports them by hand. The words after `--` reach the app as its launch arguments, which it reads with [`haylen.launchArguments`](../lua-api/haylen.md#haylenlauncharguments): after `--` on the command line of the player and of the apps of the desktops and of Apple platforms, in the extra `dev.haylen.arguments` of the intent on Android, and as the `argument` entries of the address of a web page. Any other command refuses words after `--`. On a device of an Apple platform Xcode may create profiles, app identifiers and certificates in the account of the team, which the command says before it starts Xcode and [`platforms.apple.provisioning`](../tools/distribution.md#the-apple-project) turns off.

On a simulator of an Apple platform, the install ends the app when it still runs from an earlier command, and the new one opens in its place. The simulator of an Apple TV shows its home screen for a moment first, since tvOS goes back to the home screen after the app in front ends, which would cover the app that opens. The command `haylen app test` installs the app the same way.

```sh
haylen app run samples/tests --target android -- --test PLG-030
haylen app run samples/games/sky-arena --target web --open --with-server
```

| Option | Meaning |
| --- | --- |
| `--device` | The simulator, emulator or device, by an identifier that `haylen devices` lists. The default device of the target otherwise. A target that runs on this machine, such as `player`, `macos`, `web` or `server`, takes none. |
| `--watch` | The watch that the watch app of a [companion](../tools/distribution.md#companion-apps) installs on, by an identifier that `haylen devices` lists. The watch paired with the simulator or the iPhone otherwise, or on Android the only Wear OS watch that adb reaches. |
| `--host` | The address that the development server, and the server of a web page, listen on, `127.0.0.1` by default. An address that is not one of this machine fails the command before it builds. For an Apple device, the development server listens on the address of this machine on the CoreDevice tunnel of the device unless `--host` names one. |
| `--port` | The port of the development server and of a web page, `8000` by default, or the next free one of the ten after it, which the command says. The command takes its ports before it builds and keeps them for the builds that a native change makes, so a port that `--port` names and something else uses fails the command at once. |
| `--debugger-port` | The port that an editor attaches its debugger to in Debug, `4711` by default, or the next free one, by the same rule. The summary of the run names it. |
| `--with-server` | Builds the [dedicated server](../network/dedicated-server.md#running-the-server-in-development) of the app too, starts it first, waits until it takes players and ends it with the app, in Debug alone. The server gets `--port <port>` and the app `--server <host>:<port>` in front of their launch arguments, and the words after `--` reach both. A saved file reloads in both, and a server that ends first stops the app and fails the command. |
| `--server-port` | The port of the match of the server of `--with-server`, `7400` by default, or the next free one, by the same rule, over TCP and UDP. |
| `--open` | Opens a web page in the default browser, which the server sends the headers of the `headers.json` of its site with. |

The keys that act on a running app are listed in [while the app runs](../tools/distribution.md#while-the-app-runs).

Result, once the app ends: `product` and `verification`, as for `app build`, and with `--with-server` also `server`, the product of the server.

### app test

```sh
haylen app test [app] --target <name> [--config] [--engine-config] [--architecture] [--profile <name>] [--device <identifier>] [--watch <identifier>] [--ui-test <class>] [--device-farm <device>]
```

Checks that the backend of the target runs UI tests, then builds the SDK that the target lacks, as for `app prepare`, prepares, builds and verifies the app for the device that the tests run on, unless `--architecture` names the architectures, and runs the UI tests of the app through the backend of the target. The [testing guide](../tools/testing.md#the-ui-tests) explains each runner. An app with a package in `ui-tests/server` has it play as [the server of the tests](../tools/testing.md#the-server-of-the-tests) meanwhile. For the runner of the tests on a device of an Apple platform Xcode may create profiles, app identifiers and certificates in the account of the team, which the command says before it starts Xcode and [`platforms.apple.provisioning`](../tools/distribution.md#the-apple-project) turns off.

| Target | Tests |
| --- | --- |
| `ios-simulator`, `tvos-simulator`, `visionos-simulator`, `ios`, `tvos`, `visionos` | The Swift tests of `ui-tests/apple` on the simulator or device of `--device`. |
| `ios-simulator` with a [companion](../tools/distribution.md#companion-apps) | Then the Swift tests of `ui-tests/watchos` on the watch simulator paired with the iPhone simulator, which drive the watch app. |
| `macos`, `catalyst` | The Swift tests of `ui-tests/apple` on this Mac, which takes no `--device`. |
| `android` | The Kotlin tests of `ui-tests/android` on the device of `--device`, the only one connected or an emulator that the command starts. |
| `android` with a [companion](../tools/distribution.md#companion-apps) | Then the Kotlin tests of `ui-tests/wearos` on the Wear OS watch of `--watch`, or the only one that adb reaches, which drive the Wear OS app. |
| `windows` | The Python tests of `ui-tests/windows` on this Windows machine, which takes no `--device`. |
| `linux` | The Python tests of `ui-tests/linux` on this Linux machine, on a display and a session bus that live for the run alone, which takes no `--device`. |
| `web` | The JavaScript tests of `ui-tests/web` in a headless Chrome of this machine, which takes no `--device`. |

| Option | Meaning |
| --- | --- |
| `--device` | The simulator, emulator or device, by an identifier that `haylen devices` lists. The default device of the target otherwise. |
| `--watch` | The watch of the tests of the watch app of a companion, by an identifier that `haylen devices` lists. The watch paired with the iPhone simulator otherwise, or on Android the only Wear OS watch that adb reaches. |
| `--ui-test` | A class of the UI tests to run alone, such as `CameraTests`, which repeats, so a device runs only the tests that need its hardware. A class whose file is in the folder of the tests of the watch runs there. Every class runs by default. |
| `--device-farm` | Runs the UI tests on the phones of AWS Device Farm that the option names, once for each phone, with `--target android` or `ios`, instead of a device of this machine. It takes neither `--device` nor `--ui-test`. |

Result: `app`, `target`, `device`, `screenshots`, the folder of the screenshots of the tests, and `watch`, the watch that the tests of the watch app ran on, when they ran. A run whose classes are all tests of the watch has no `device`. A run on Device Farm gives `target`, `devices`, the names of the phones, and `output`, the folder of the files of its jobs.

### app check

```sh
haylen app check [app] --target <name> [--config] [--engine-config] [--architecture] [--profile <name>] [--device <identifier>] [--graphics-api <api>] [--until-quit] [-- <argument>...]
```

Checks that the backend of the target checks the start of apps, then builds and verifies the app as `app test` does and checks through the backend of the target that it starts and ends as it should. The words after `--` reach the app as its launch arguments, as for `app run`. An app that quits with a status other than 0 during the check fails it. The [testing guide](../tools/testing.md#the-start-check-of-an-app-on-the-web) explains each check.

| Target | Check |
| --- | --- |
| `web` | Opens the page of the app in a headless browser on WebGPU and WebGL2, or on the API of `--graphics-api`, and checks its start and the order its splash loads in. |
| `android` | Starts the app on the device of `--device`, the only one connected or an emulator that the command starts, and checks that it draws and keeps running without an error. |
| `macos`, `catalyst` | Starts the app on this Mac and checks that it ends with the status 0 when its window closes and when the Dock quits it. |

| Option | Meaning |
| --- | --- |
| `--device` | The emulator or device of Android, by an identifier that `haylen devices` lists. |
| `--graphics-api` | The API that the pages of the web draw through alone, `webGpu` or `webGl2`. |
| `--until-quit` | Follows the pages of the web until the app quits by itself, such as an app that runs its own tests from its launch arguments, and fails when it quits with a status other than 0 or does not quit within the bound of the check. A Mac app is quit by the check itself, and Android tells no one the status of an app, so their checks refuse it. |

Result: on the web `app`, `configuration`, `graphicsApis`, `site` and `log`, which holds the lines that the app wrote to the console of its page, as a list for each graphics API, on Android `app`, `target`, `configuration`, `device` and `graphicsApi`, and on a Mac `app`, `target`, `configuration` and `ways`.

### app package

```sh
haylen app package [app] --target <name> [--format <format>] [--config] [--engine-config] [--architecture] [--profile <name>] [--previous-release <folder>] [--output <folder>] [--option <name>=<value>]
```

Checks that the backend of the target packages apps, or that a plugin of the app adds the format, and that no plugin of the app works only in other formats, then builds and verifies the app, in Release by default, and packages it in a format of the backend of its target or of a [tool extension](../tools/extensions.md#kinds) of a plugin. The package steps of the plugins run before the package and their signers after it. The packages go to `dist/` of the app folder unless `--output`, or `-o` for short, names another folder. The release of the build follows the release that `--previous-release` names, as for `app prepare`, such as the depots of the live Steam build. The format comes from `--format`, and a build profile without `--format` packages the app in every format of its `formats`, while `--format` with such a profile names one of them. For the formats `ipa` and `pkg` Xcode may create profiles, app identifiers and certificates in the account of the team, which the command says before it starts Xcode and [`platforms.apple.provisioning`](../tools/distribution.md#the-apple-project) turns off.

| Target | Format | Options |
| --- | --- | --- |
| `windows`, `linux` | `installer`: the Inno Setup installer of Windows, or the `.deb` package and the AppImage of Linux, whose AppImage needs the `category` of the app and the AppImage generator of CPack, which CMake has from 4.2. | None. |
| `windows` | `msix`: the MSIX package of the installed app, signed with the certificate that the environment names, whose subject is its publisher. | None. |
| `windows`, `linux` | `steam`: the depots of the app and of its named packs with the build scripts of SteamPipe. | `appId`, `depots` as `<name>=<id>` once per depot, such as `--option depots=windows=481` for one depot, and `branch`. |
| `macos`, `catalyst` | `dmg`: the disk image of the app, signed with the Developer ID identity that the environment names, notarized and stapled, or signed ad hoc without one. | None. |
| `macos`, `catalyst` | `pkg`: the installer package of the Mac App Store. | None. |
| `ios`, `tvos`, `visionos` | `ipa`: the archive of the app, signed for where it goes. | `method`, which has no default: `app-store-connect`, `release-testing`, `enterprise` or `debugging`. |
| `server` | `container`: the container image of a Linux server, which Docker builds and tags `<executable>:<version>`. | None. |
| `android` | `bundle`: the Android App Bundle with its asset packs, for phones, tablets and Android TV. | None. |
| `android` | `wear`: the Android App Bundle of a build for the watches of Wear OS, `<identifier>-wear.aab`, which a build profile whose `formats` name `wear` builds. | None. |
| `android` | `automotive`: the Android App Bundle of a build for the cars of Android Automotive OS, `<identifier>-automotive.aab`, which a build profile whose `formats` name `automotive` builds. | None. |
| `android` | `apks`: the APK set of a connected device, built from the bundle in the local testing mode of Google Play and installed. | `device`. |

A Mac app ships for both processors of the Mac unless `--architecture` names one.

Result: `formats` (the formats it made), `files` (the paths of the packages), `build` (the build folder of the product) and `warnings` (the warnings of the command, such as a disk image that is signed ad hoc).

### app sign

```sh
haylen app sign [app] --target <name> [--kind release|debug] [--option <name>=<value>]
```

Creates a signing key of the app for a target whose backend makes keys. The target `android` writes the keystore, the certificate and the properties of the key into `platform/android/keystore/` of the app, which the `.gitignore` of every app keeps out of its repository.

| Option | Meaning |
| --- | --- |
| `--kind` | `release`, the default, for the upload key of release builds, or `debug` for a debug key of the app. |
| `--option alias=<alias>` | The alias of the key, `upload` by default. |
| `--option password=<password>` | The password of the keystore and the key, `upload` by default. |
| `--option name=<name>` | The distinguished name of the certificate, `CN=Upload, OU=Upload, O=Upload, L=Upload, ST=Upload, C=BR` by default. |
| `--option force=true` | Replaces a key that the app already has. Only `true` replaces it, `false` keeps it, and any other value is an error. |

Result: `files`, the paths that the command wrote.

### app zip

```sh
haylen app zip [app] [--profile <name>] [--output <file>]
```

Zips the package of the app: `haylen.json`, `content/` and the `plugin.json` of every plugin under `plugins/<id>/`, wherever the plugin comes from, with `source/` and the `source/` of every plugin for an app that runs Lua. It compiles the shaders and encodes the images of the profiles of `textures` first, with the tools of the SDK of this machine. The zip belongs to no platform, so its textures take the formats that every device reads, and a format that a profile lists for one platform shows only in a build of that platform. The zip goes to `app.zip` in the current folder unless `--output`, or `-o` for short, names another file. Any player and the web runtime run it as it is. It holds no [shader packages of 3D](../3d/rendering.md#features-of-3d) of the engine, which belong to a device, so an app that draws in 3D plays from the zip in a player of the SDK, or inside an app that [launches or embeds](../platform/embedded-apps.md#the-shaders-of-3d) it and carries them.

Result: `output`, the path of the zip, and `fileCount`, the number of files it holds.

### app bake boolean

```sh
haylen app bake boolean [app] --model <file> --node <name> --with <name> [--operation union|subtract|intersect] [--output <file>]
```

Combines the meshes of two nodes of a glTF file of the content of the app where both stand in the file, as the [procedural guide](../3d/procedural.md#shapes-that-never-change) describes. The option `--operation` joins both meshes with `union`, the default, cuts the mesh of `--with` out of the mesh of `--node` with `subtract`, or keeps what both share with `intersect`. The node that `--node` names keeps its place and takes the result, whose faces keep their materials and their texture coordinates, and the other node no longer shows a mesh. Other nodes that show the same meshes keep them. It writes the model itself unless `--output` names another file of the content of the same form, which lies in the folder of the model when the model names files beside it, such as the buffer of a `.gltf` file. A name that no node or several nodes of the file have, a node without a mesh or one whose mesh has a skin, morph targets, copies or levels of detail fails with a sentence that names it, and so do meshes that are not closed and a result without a face.

Result: `model`, `node`, `with`, `output`, the file it wrote, and `report`, the lines of the model tool.

### app bake collision

```sh
haylen app bake collision [app] --model <file> [--output <file>] [--max-hulls <count>] [--resolution <voxels>] [--max-vertices <count>]
```

Splits the triangle mesh of every collider of a body that moves by itself in a glTF file of the content of the app, such as `models/robot.glb`, into convex hulls, which a dynamic body takes and a triangle mesh is not, and writes the hulls into the file through `KHR_physics_rigid_bodies`, as the [3D physics guide](../3d/physics.md#baking-convex-hulls) describes. It writes the model itself unless `--output` names another file of the content of the same form, which lies in the folder of the model when the model names files beside it, such as the buffer of a `.gltf` file. The model tool `haylen-model` of the SDK of this machine bakes the hulls with V-HACD, which `--max-hulls`, 64 by default, `--resolution`, 400000 voxels by default, and `--max-vertices`, 64 points by default, steer. A model outside the content, one that is no glTF file or one without such a collider fails with a sentence that says what to change.

Result: `model`, `output`, the file it wrote, and `report`, the lines of the model tool, one for each collider it split.

### app bake fracture

```sh
haylen app bake fracture [app] --model <file> --node <name> [--output <file>] [--pieces <count>] [--seed <number>] [--min-piece-size <meters>]
```

Splits the convex hull of the mesh of the node named by `--node` in a glTF file of the content of the app into the pieces that it breaks into, the cells of random points inside it, and writes them into the file, as the [3D physics guide](../3d/physics.md#fracture) describes. Each piece is a mesh with flat normals and the material of the mesh of the node, and a root node of a scene of its own named after the node, which nothing that shows the scenes of the file shows and which `physics3d.piecesFromGltf` reads. It writes the model itself unless `--output` names another file of the content of the same form, which lies in the folder of the model when the model names files beside it, such as the buffer of a `.gltf` file. The option `--pieces`, from 2 to 256, is 12 by default, `--seed`, 1 by default, splits the node another way, and `--min-piece-size` in meters, 0.05 by default, leaves out the cells thinner than it. A name that no node or several nodes of the file have, a node without a mesh or a file that already holds the pieces of the node fails with a sentence that says what to change. The model tool reads the options of both bakes through the types `CollisionBake` and `FractureBake` of its [type registry](../core/types.md), which give each option its default, its unit, its hint and its range, so a value outside the range, such as 300 pieces, fails with a sentence that names the option and its range.

Result: `model`, `node`, `output`, the file it wrote, and `report`, the lines of the model tool.

### app bake impostors

```sh
haylen app bake impostors [app] --model <file> [--output <file>] [--node <name>] [--views <count>] [--view-size <pixels>] [--hemisphere]
```

Bakes a glTF file of the content of the app, such as `models/tree.glb`, into its impostor, a GLB file that shows the model from every side on two triangles, for the copies that stand far from the camera, as the [guide of surfaces](../3d/surfaces.md#impostors) describes. It writes the file beside the model, `models/tree-impostor.glb`, unless `--output` names another `.glb` file of the content, and the model stays as it is. The option `--node` bakes the node of that name with everything under it instead of the whole model. The option `--views`, from 2 to 64 and 12 by default, gives the views along each side of their square grid, and `--view-size`, from 16 to 1024 and 128 by default, the pixels along each side of a view, whose images together span at most 16384 pixels. The option `--hemisphere` bakes the views from above the horizon alone, for a model that no camera sees from below. A model outside the content, one that shows no triangle, a name that no node or several nodes of the file have, an output that is the model itself or an option out of its range fails with a sentence that says what to change.

Result: `model`, `output`, the file it wrote, and `report`, the lines of the model tool.

### app bake lightmaps

```sh
haylen app bake lightmaps [app] --model <file> [--output <file>] [--sky <file>] [--sky-color <color>] [--moving <node>] [--real-time <node>] [--mixed <node>] [--light-probes] [--reflection-probes] [--room <node>] [--probe-spacing <meters>] [--probe-resolution <pixels>] [--directional] [--bicubic] [--density <texels>] [--size <texels>] [--samples <count>] [--bounces <count>] [--light-radius <meters>] [--sky-intensity <factor>] [--threads <count>]
```

Bakes the light of the scene that a glTF file of the content of the app shows, such as `models/house.glb`, into lightmaps for the meshes that stand still, as the [lightmaps guide](../3d/lightmaps.md) describes. It writes the file beside the model, `models/house-lit.glb`, unless `--output` names another one in the same folder, and the model stays as it is. The model tool `haylen-model` of the SDK of this machine bakes them on the processor. Its options are:

| Option | Default | Meaning |
| --- | --- | --- |
| `--sky` | The image-based light of the model | The panorama of the content that lights the scene, an image twice as wide as it is high, such as `skies/noon.hdr` or `skies/noon.exr`. A `.ktx2` texture is no panorama, so name the image it was made from. |
| `--sky-color` | None | The color of a plain sky, such as `"#87B5E0"`, in place of a panorama. |
| `--moving` | None | The name of a node that the app moves, which takes no lightmap and throws no baked shadow. The option repeats. |
| `--real-time` | None | The name of the node of a light that stays out of the lightmaps. The option repeats. |
| `--mixed` | None | The name of the node of a [mixed light](../3d/lightmaps.md#mixed-lights), which lights in real time while its bounces and the shadows of what stands still are baked. The option repeats. At most four mixed lights reach one place. |
| `--light-probes` | Off | Bakes [light probes](../3d/lightmaps.md#light-for-what-moves) too, which light what moves through the scene. |
| `--reflection-probes` | Off | Bakes reflection probes too, which smooth surfaces mirror. |
| `--room` | None | The name of the node of a room that takes probes of its own, in place of one box around the whole scene. The option repeats. |
| `--probe-spacing` | `1.5` | The most meters between two light probes, from 0.1 to 100. |
| `--probe-resolution` | `128` | The side of a face of a reflection probe in pixels, a power of 2 from 16 to 512. |
| `--directional` | Off | Bakes where the light comes from too, so the [normal maps](../3d/lightmaps.md#normal-maps-in-baked-light) of the materials show in the baked light. |
| `--bicubic` | Off | Blends the texels of the lightmaps by a cubic curve, which hides their steps up close. |
| `--density` | `16` | The texels for each meter of a surface, from 0.01 to 1024. |
| `--size` | `2048` | The longest side of a lightmap in texels, from 64 to 8192. |
| `--samples` | `256` | The paths of light of each texel, from 64 to 65536. More take longer and leave less noise. |
| `--bounces` | `8` | The most surfaces that light bounces off, from 0 to 64. |
| `--light-radius` | `0.05` | The radius of the point and spot lights in meters, from 0 to 100, which softens their shadows. |
| `--sky-intensity` | `1` | The factor of the light of the sky. |
| `--threads` | Every processor | The threads that the bake runs on. The lightmaps are the same for any count. |

A file that holds lightmaps already, one where nothing takes a lightmap, a mesh that does not fit a page, a panorama of another shape, a fifth mixed light over one place, a mixed light that the file moves, a room that moves, that holds no mesh or that takes more probes than a grid holds, a `--room` without probes to bake or a name without a node fails with a sentence that says what to change.

Result: `model`, `output`, the file it wrote, and `report`, the lines of the model tool, one for each node that takes no lightmap with its reason, one for each image and one for the probes of each room.

### app bake navmesh

```sh
haylen app bake navmesh [app] --model <file> [--output <file>] [--agent-radius <meters>] [--agent-height <meters>] [--agent-max-climb <meters>] [--agent-max-slope <radians>] [--area <node>=<area>] [--moving <node>] [--obstacles] [--max-obstacles <count>] [--bounds <six numbers>] [--cell-size <meters>] [--cell-height <meters>] [--tile-size <meters>] [--partition watershed|monotone|layers] [--region-min-area <area>] [--region-merge-area <area>] [--edge-max-length <meters>] [--edge-max-error <meters>] [--polygon-max-vertices <count>] [--detail-sample-distance <meters>] [--detail-sample-max-error <meters>] [--no-filter-low-obstacles] [--no-filter-ledges] [--no-filter-low-ceilings]
```

Bakes the ground of the scene that a glTF file of the content of the app shows, such as `levels/harbor.glb`, into a `.navmesh3d` file, which the app loads as the asset `navMesh3d` and moves agents over, as the [navigation guide](../3d/navigation.md#a-mesh-in-the-content-of-the-app) describes. It writes the file beside the model with its name, `levels/harbor.navmesh3d`, unless `--output` names another one of the content, and the model stays as it is. The meshes that stand still make the ground, and a node that a clip of the file moves stays out with everything under it. Its options are:

| Option | Default | Meaning |
| --- | --- | --- |
| `--agent-radius` | `0.6` | The radius of the agent in meters, which the mesh keeps from walls and ledges. |
| `--agent-height` | `2` | The height in meters that the agent needs above the ground. |
| `--agent-max-climb` | `0.9` | The highest step in meters that the agent climbs. |
| `--agent-max-slope` | `0.785398` | The steepest slope in radians that the agent walks. |
| `--area` | `ground` for every node | The [area](../3d/navigation.md#areas-and-filters) of a node with everything under it, such as `Lake=water`, or `Roof=none` for ground that nobody walks. The option repeats, and the area named later wins where two surfaces meet. |
| `--moving` | None | The name of a node that the app moves, such as a door, which stays out of the mesh with everything under it. The option repeats. |
| `--obstacles` | Off | Lets [obstacles](../3d/navigation.md#obstacles) carve the mesh while the app runs. |
| `--max-obstacles` | `256` | How many obstacles the mesh holds at once, from 1 to 65536. |
| `--bounds` | The whole scene | The smallest and the largest corner of the box to bake in meters, such as `-20 0 -20 20 3 20`. |
| `--cell-size` | `0.3` | The side of a voxel on the ground in meters, from 0.01 to 100. Smaller voxels follow the model closer and bake slower. |
| `--cell-height` | `0.2` | The height of a voxel in meters, from 0.01 to 100. |
| `--tile-size` | `32` | The side of a tile on the ground in meters. |
| `--partition` | `watershed` | How the ground of a tile [splits into regions](../3d/navigation.md#partitions), `watershed`, `monotone` or `layers`. |
| `--region-min-area` | `6` | The smallest island of ground that stays, in square meters. |
| `--region-merge-area` | `36` | Regions smaller than this many square meters merge into larger neighbors. |
| `--edge-max-length` | `12` | The longest edge of a polygon along a wall in meters, `0` for no limit. |
| `--edge-max-error` | `0.4` | How far the outline of a polygon may stray from the voxels in meters. |
| `--polygon-max-vertices` | `6` | The most corners of a polygon, from 3 to 6. |
| `--detail-sample-distance` | `1.8` | The spacing in meters of the samples that follow the height of the ground, `0` for none. |
| `--detail-sample-max-error` | `0.2` | How far the detail of the ground may stray from the voxels in height, in meters. |
| `--no-filter-low-obstacles` | Off | Lets obstacles lower than the climb, such as curbs, stop the agent. |
| `--no-filter-ledges` | Off | Keeps the ground at ledges higher than the climb. |
| `--no-filter-low-ceilings` | Off | Keeps the ground under ceilings lower than the agent. |

The settings mean what the [settings of `navigation3d.buildNavMesh`](../lua-api/navigation3d.md#settings) mean. A model without a mesh that stands still, a name that no node or several nodes of the file have, a scene where the agent finds no ground or a setting out of its range fails with a sentence that says what to change.

Result: `model`, `output`, the file it wrote, and `report`, the lines of the model tool, one for each node that it left out and the triangles, tiles and polygons of the mesh.

### app bake vertex-animation

```sh
haylen app bake vertex-animation [app] --model <file> [--output <file>] [--node <name>] [--clips <names>] [--held-clips <names>] [--frames-per-second <frames>] [--levels <count>] [--tangents]
```

Bakes the clips of a glTF file of the content of the app, such as `models/fan.glb`, into a `.vertexanimation` file, which the app loads as the asset `vertexAnimation3d` and shows thousands of times without a skeleton, as the [guide of surfaces](../3d/surfaces.md#crowds) describes. It writes the file beside the model with its name, `models/fan.vertexanimation`, unless `--output` names another one of the content, and the model stays as it is. The option `--node` bakes the node of that name with everything under it instead of the whole model, `--clips` takes the names of the clips to bake apart by commas, such as `idle,cheer`, in the order they get, or every clip without it, and `--held-clips` names the ones that hold their last frame instead of looping. The option `--frames-per-second`, 30 by default, takes a number from 1 to 240, `--levels`, 0 by default, adds up to 8 levels of detail to the mesh, each with half the triangles of the one before it, and `--tangents` bakes the tangents too, which only a surface that reads normal maps needs. A name that no node or several nodes of the file have, a clip that the file lacks, a node without meshes or more frames than one texture holds fails with a sentence that says what to change.

Result: `model`, `output`, the file it wrote, and `report`, the lines of the model tool, one for each clip it baked.

### app import

```sh
haylen app import [app] --model <file> [--output <file>] [--scale <meters>] [--source <origin>] [--license <license>] [--author <name>]
```

Converts a model of another format than glTF into a GLB file of the content of the app through Blender, which the command runs without a window, so the app builds on machines without Blender. It reads FBX, OBJ, STL, PLY, USD, USDZ, Alembic, Blender files and BVH, and writes a GLB file in meters with `+Y` up, the conventions of the [3D coordinates](../3d/coordinates.md). The option `--scale` gives the meters of one unit of the model for the formats without a unit, such as `0.01` for an OBJ file in centimeters, and is 1 by default. A GLB file that needs no change is copied as it is, and a glTF file that uses an extension that only Blender still reads, such as `KHR_materials_pbrSpecularGlossiness`, goes through Blender too. The file goes to `models/<name>.glb` unless `--output` names a GLB file of the content, such as `models/ship.glb`. A model inside the content needs no command, since every build [converts it](../3d/models.md#models-in-the-content), so the command refuses one. The options `--source`, `--license` and `--author` name where the model came from, its license and who made it, which the GLB file keeps in its metadata of `KHR_xmp_json_ld`, and without them it keeps what the model itself names and its path. The command prints what the GLB file leaves out and each file that the model names and that does not exist. The command `haylen doctor` shows the Blender that it finds, Blender 4.2 or later, where `HAYLEN_BLENDER` names its program or where each system installs it, and a machine without one fails with the sentence that says how to install it.

Result: `source`, the model it read, and `output`, the GLB file it wrote, as a path of the content.

### app export

```sh
haylen app export [app] --model <file> --format usdz|usd|obj|stl|ply|fbx --output <file> [--scale <units>]
```

Writes a GLB or glTF file in another format through Blender run without a window, such as USDZ for the previews of augmented reality or OBJ, STL and PLY for 3D printing. The model is a file of the content of the app, such as `models/ship.glb`, or the path of a file, and the output ends with the suffix of its format. The option `--scale` gives the units of the file for each meter of the model, 1 by default, such as `1000` for an STL file in millimeters, the unit that programs of 3D printing read. USD, USDZ and FBX take the skeletons, the shape keys and the first animation of the model with its materials and textures, OBJ its materials, whose textures go into the folder `textures` beside the file, and STL and PLY its shape alone. USD, USDZ, FBX and OBJ have `+Y` up, and STL and PLY `+Z`.

Result: `source`, `format` and `output`, the file it wrote.

### app serve

```sh
haylen app serve [app] [--profile <name>] [--host <address>] [--port <port>]
```

Serves the zipped package of a Lua app and its development server on the local network, until the key `q` or Ctrl+C. A player on another device downloads the package from the address that the command prints and plays it with hot reload. The server listens on every address of this machine unless `--host` names one, on the port `8000`, or the next free one, unless `--port` names another. The zip is the one of [`app zip`](#app-zip), so its textures take the formats that every device reads, not those that a profile lists for one platform, and an app that draws in 3D takes the shaders of 3D of the app that plays it on the device.

Result: `url`, the address of the zip.

### app capture

```sh
haylen app capture [app] [--frames <count>] [--port <port>]
```

Asks every app that `app run` or `app serve` plays in development in another terminal to capture its next frames on the GPU, one frame unless `--frames` names more, and prints the path of each capture file in the storage of the app. While two runs of the app play at the same time, name the one that captures with `--port`, the port of its development server.

Result: `results`, what each app answered.

### serve

```sh
haylen serve [folder] [--host <address>] [--port <port>] [--coep <policy>] [--coop <policy>] [--open]
```

Serves a folder, the current folder unless the command names one, such as a site that `app build --target web` made, with the types, ranges and headers that WebAssembly pages need, until Ctrl+C. A site with a `headers.json` gets its headers from it, as [the web site](../tools/distribution.md#the-web-site) describes, and refuses `--coep` and `--coop`. The options `--host`, `--port` and `--open` mean what they mean for `app run`.

| Option | Meaning |
| --- | --- |
| `--coep` | The `Cross-Origin-Embedder-Policy` of a folder without `headers.json`: `require-corp`, `credentialless` or `off`, the default. |
| `--coop` | The `Cross-Origin-Opener-Policy` of a folder without `headers.json`: `same-origin`, `same-origin-allow-popups` or `off`, the default. |

Result: `folder` and `url`.

## Plugins and projects

### plugin add

```sh
haylen plugin add <plugin> [app] [--ref <ref>] [--path <folder>] [--reference]
```

Adds a plugin to an app and lists it in `haylen.json`. The plugin is a folder, a git repository at the branch, tag or commit of `--ref`, or a zip archive, an `https` address or a path whose name ends in `.zip`, with the plugin at its root or in the folder that `--path` names. Without `--reference` the command copies the plugin into `plugins/<id>/` of the app. With it, `haylen.json` names the folder, the repository or the archive as where the plugin comes from, and `haylen.lock` pins a repository to its current commit and an archive to its SHA-256. A required parameter without a value gets an empty text in `haylen.json` to fill in, while a parameter whose default names a variable of the [environment](haylen-json.md#values-of-the-environment), such as a secret one, gets nothing there.

Result: `id` and `version`.

### plugin update

```sh
haylen plugin update <id> [app]
```

Pins a plugin that comes from a git repository to the commit that its branch or tag names now, or a plugin that comes from a zip archive to the SHA-256 of the file that its address or path holds now, in `haylen.lock`.

Result: `id` with the entry of `haylen.lock`, `git`, `ref` and `commit` for a repository or `archive` and `sha256` for an archive.

### plugin remove

```sh
haylen plugin remove <id> [app]
```

Removes a plugin from `haylen.json` and `haylen.lock`, and deletes its copy under `plugins/`. A folder or repository that the app referenced stays as it is.

Result: `id`.

### plugin list

```sh
haylen plugin list [app]
```

Lists the plugins of an app in a table with their versions, the platforms they support, where they come from and their state, then whether the environment sets the variable of each secret parameter, and then the problems that keep each one from building. A folder under `plugins/` of the app that `haylen.json` does not list shows as not listed, since no build carries it. A secret parameter takes its value from the environment variable that `haylen.json` or its `plugin.json` names, so the list says whether that variable is set without showing its value, and a required secret whose variable is not set is a problem.

```text
Plugins  2
  Plugin         Version  Platforms            Source                 State
  device-camera  1.2.0    apple, android, web  plugins/device-camera  ● Ready
  stray          1.0.0    fake                 plugins/stray          ○ Not listed

Secrets of "device-camera"  1
  ● The variable "CAMERA_KEY" of "key" is set.
```

Result: `plugins`, each with `id`, `version`, `platforms`, `source`, `problems`, `listed`, whether `haylen.json` lists it, and `secrets`, each with `name`, `variable`, `required` and `set`, whether the environment sets the variable.

### plugin new

```sh
haylen plugin new <folder> [--id <id>] [--package <package>]
```

Creates a plugin from `templates/plugin` in a folder that does not exist or is empty, with its id in dash-case, the folder name unless `--id` names another. The option `--package` names the Kotlin package of its Android part, which is `com.haylen.plugins.` with the id without dashes without it. No part of that package may be a word that Java reserves, since Gradle writes Java sources into it, so the command refuses a plugin named `switch` without a `--package`. Its native part on every platform answers its method and sends its event from the first build.

Result: `id` and `folder`.

### plugin package

```sh
haylen plugin package <folder> --target <name> [--target <name> ...] [--architecture <name> ...] --output <folder>
```

Writes into `--output`, a folder outside the plugin, a copy of the plugin in `<folder>` whose engine part ships as prebuilt binaries instead of its source, so a closed plugin reaches apps without its code. The copy holds every file of the plugin but the folder of the CMake project of its engine part, whose place the binaries take with `haylen-engine-part.json`, and a `plugin.json` whose engine part names them with `prebuilt`. The backend of each `--target` builds the binaries with the SDK of the current engine sources in its Release configuration, which the command builds first where no installed SDK holds it, for each `--architecture`, or for the default architectures of the target without one. The side module of the web needs the dynamic runtime in the web SDK, which `sdk build --target web --dynamic-runtime` builds. Each binary is checked before it is written, and a later run for other targets into the same folder adds their binaries to the ones of the same plugin version and contract version. The [distribution guide](../tools/distribution.md#prebuilt-engine-parts) describes the binaries of each target and the rules they keep.

Result: `id`, `folder`, `contract`, the version of the plugin contract that the binaries run on, and `slices`, the binaries as `haylen-engine-part.json` lists them.

### plugin run

```sh
haylen plugin run <name> [app] [--target] [--config] [--engine-config] [--architecture] [--profile <name>] [--plugin <id>] [-- <argument> ...]
```

Runs the command `name` that a [tool extension](../tools/extensions.md) of a plugin of the app adds in its `commands`, in the folder of the app, with the words after `--` as its arguments. The plugins of the app resolve for the target, so the command receives the values of the parameters of its plugin there. When several plugins add a command of that name, `--plugin` names the plugin whose command runs.

Result: `plugin`, `extension`, `command` and `result`, the result that the command wrote.

### plugin test

```sh
haylen plugin test <folder>
```

Builds the tests of the plugin in a folder, the CMake project of its folder `tests`, against the desktop SDK of this machine in its Release configuration, which the command builds first where no installed SDK holds it, and runs them, with their results printed as they run. The project adds the engine part of the plugin and links the test kit `haylen::test`, whose fakes of the services of the plugin contract stand in for the engine, whose harness runs the engine part through its definition and whose GoogleTest runs the tests, so they need no engine, window or device. Its executable is `haylen-plugin-<id>-tests`, which `haylen plugin new` writes. The command fails when the plugin has no `tests/CMakeLists.txt`, when the project builds no executable of that name and when a test fails. The [testing guide](../tools/testing.md#the-tests-of-a-plugin) describes the tests of a plugin.

Result: `id` and `program`, the path of the executable of the tests.

### project inspect

```sh
haylen project inspect [app] [--target] [--config] [--engine-config] [--architecture] [--profile <name>]
```

Shows the resolved project of the app for a target and a [build profile](../tools/distribution.md#build-profiles) without generating anything. It shows the target, the profile, the backend and the SDK slice of every architecture, and the oldest system version with where it comes from and why. It lists the plugins in load order with the parts that apply to the target, where `haylen.json` lists them, in `plugins` or in the profile, and their parameters. It lists the settings of the sections of `platforms` that apply to the target, each with the key of `haylen.json` it comes from or, for a setting that the app leaves out, the default of the backend, such as `platforms.ios.devices`, with the `afterPrepare` scripts of the app, every [variable of the environment](haylen-json.md#values-of-the-environment) that `haylen.json` and the plugins read for the target, with its key, its file and whether it is set but never its value, every key of the sections of the engine, `graphics3d`, `physics2d`, `physics3d`, `textures`, `models` and `xr`, with the key of `haylen.json` it comes from or, for a key that the app leaves out, the default of the engine, the [optional built-in plugins](../core/plugins.md#optional-built-in-plugins) that the program of the app links, and every merged contribution with its owners, with every [condition](plugin-json.md#conditions) of a contribution of a plugin and its result. It lists the shader packages of 3D with the variants and the bytes that the [features of 3D](../3d/rendering.md#features-of-3d) of the app keep against the full packages of the SDK, which the content tool of the desktop SDK of this machine measures without writing anything, so the command stops with the `haylen sdk build` command to run when no installed SDK holds that tool. It ends with the reports of the [tool extensions](../tools/extensions.md#kinds) of the plugins, each under its title. Each part is a group with a table.

```text
Haylen Tests for web, Debug, with the backend web

Projects  1
  Target                   SDK                    Minimum system  Reason
  web-wasm32-device-debug  build/sdk/web-release  0               From the SDK build/sdk/web-release. The SDK runs on no older system.

Plugins  2
  Plugin       Version  Parts     Folder                             Origin                    Parameters
  native-base  1.0.0    lua, web  samples/tests/plugins/native-base  The "plugins" of the app  {}
  native-demo  1.0.0    lua, web  samples/tests/plugins/native-demo  The "plugins" of the app  {"greeting": "Hello from haylen.json", "tickInterval": 1}
```

The group of the shader packages of 3D lists every package. On Linux, for an app whose `graphics3d.features` is `["shadows"]`, it starts like this:

```text
Shaders of 3D  25
  Package     Variants  Bytes
  bloom3d     4 of 4    7 KB of 7 KB
  contact3d   0 of 2    0 KB of 8 KB
  denoise3d   0 of 3    0 KB of 10 KB
  exposure3d  3 of 3    4 KB of 4 KB
```

Result: `app`, `profile`, which is `null` without one and otherwise holds its `name` and `formats`, `backend`, `identity`, `targets`, `engineSections`, the keys of the sections of the engine with their origins, `shaders` and `reports`, each report with its `title` and its `rows` of `name` and `value`. The `shaders` hold `declared`, which is `false` for an app without `graphics3d.features`, `bytes` and `fullBytes` of every package, and `packages`, each with `name`, `keptVariants`, `variants`, `bytes` and `fullBytes`. The `app` holds `folder`, `name`, `identifier`, `identifierGenerated`, which is `true` for an identifier that the tooling generated, `version`, `build`, `category`, which is `null` without one, and `kind`. The `targets` hold one entry per architecture, with `target`, which holds the `name` of the target, `platform`, `kind`, `engineConfiguration`, `sdk`, `minimumSystemVersion`, `plugins`, each with its `origin`, `contributions`, `conditions`, `settings`, `nativeLibraries`, `engineParts`, `builtInPlugins`, the ids of the optional built-in plugins that the app links, and `permissions`. The `minimumSystemVersion` and each key of `engineSections`, such as `xr.modes`, hold `value`, `origin` and `justification`. Each contribution holds `type`, `fields`, `owners` and `origins`, and each condition holds `type`, `owner`, `origin`, `when` and `holds`, whether the contribution reached the project. The `settings` hold each key of each section with its `value` and its `origin`, such as `haylen.json at platforms.apple.team`, or a sentence that names the default of the backend.

## Machine and SDKs

### doctor

```sh
haylen doctor [--target <name>]
```

Shows, for every target or for one, its backend, the engine port that builds its engine, its installed SDKs and every tool it needs with its version and path, and what is missing with how to get it. The tools are those that build the app and those that its engine port builds the engine with, such as the Metal toolchain of Xcode for every Apple target and for the player on a Mac, since the first build of an app also builds its engine SDK. It downloads nothing and accepts no license.

The group `Targets` holds a table of the targets with their state: ready, without an SDK yet, which the first app build builds, with an SDK built by an older Haylen or unreadable, which a new build replaces, with problems, or of another host. The group `Tools` lists each tool once, with the targets that need it, and a tool that the tooling brings itself, such as Gradle, shows a hollow dot until the first build downloads it, and the group `Problems` lists every problem once. With `--target`, the description of the target and the operations of its backend follow its row. The group `Optional tools` lists the tools that no target needs and that some commands run, Blender for `haylen app import` and `app export`, with what each one is for, and a hollow dot with how to install the ones that this machine lacks, which is no problem of the machine.

```text
Haylen 0.0.1 on macos arm64

Targets  13
  Target              Backend  Engine port                 SDK      State
  android             android  android                     —        ○ No SDK yet
  macos               apple    apple                       Release  ● Ready
  catalyst            apple    apple as ios-maccatalyst    —        ○ No SDK yet
  visionos-simulator  apple    apple as xros-simulator     —        ○ No SDK yet
  windows             desktop  desktop as desktop-windows  —        × Other host
  web                 web      web                         Release  ● Ready

Tools  21
  Tool                    Version        Targets             Path
  ● Android SDK           —              android             /Users/me/Library/Android/sdk
  ● Android NDK           30.0.16248370  android             /Users/me/Library/Android/sdk/ndk/30.0.16248370
  ● Android platform      37.2           android             /Users/me/Library/Android/sdk/platforms/android-37.2
  ○ bundletool            1.18.3         android             Downloads with the first build
  ● cmake                 4.5.1          12 targets          /Users/me/haylen/.venv/bin/cmake
  ● haylen-shaderc        1.0.0          12 targets          /Users/me/haylen/.tools/haylen-shaderc-5a30998/haylen-shaderc
  ● Xcode                 27.2           10 targets          /Applications/Xcode.app/Contents/Developer
  ● Metal toolchain       32023.928      10 targets          /private/var/run/…/Metal.xctoolchain/usr/metal/current/bin

Problems  2
  ✗ The target "windows" builds only on windows, and this machine runs "macos".
  ✗ The target "linux" builds only on linux, and this machine runs "macos".

Optional tools  1
  Tool       Version  Used for                                                Path
  ● Blender  4.5.3    Imports and exports models of other formats than glTF  /Applications/Blender.app/Contents/MacOS/Blender
```

Result: `host` (`system`, `architecture`), `problems` (the backends and engine ports that did not load) and `targets`, each with `target`, `backend`, `operations`, `port`, `sdk`, `tools` (each with `name`, `role`, `version`, `path`, `problem` and `package`, the package of the installer of its SDK that installs it, such as `ndk;30.0.16248370` of the SDK Manager of Android, or null), `problems` and `ready`, and `optionalTools`, each with the fields of a tool and `use`, what it is for.

### devices

```sh
haylen devices
```

Lists the simulators, emulators and devices that the backends of this machine launch apps on, in the groups that the backends declare in their descriptions, Android, iOS and iPadOS, tvOS, visionOS and watchOS for the backends of the repository, and then a group for each system that no backend groups. Each group holds a table of its devices with their name, their kind, their system with its version, their state and the identifier that `--device` takes. The devices come first, then the ones ready for a run, then the newest system. The Android group also lists the virtual devices of this machine that no emulator runs, such as the emulators of the watches of Wear OS and of the cars of Android Automotive OS, which it reads from the configuration of the Android SDK, and the desktop head unit of Android Auto, which shows the car display of a connected phone, all off, since a run reaches only what runs: their identifier with `--device` names the step that starts them. The watchOS group lists the watch simulators that pair with an iPhone simulator and the Apple Watches paired with an iPhone of this Mac, which take no target of their own, since the watch app of a [companion](../tools/distribution.md#companion-apps) installs with the iPhone app. A filled dot marks a device that is ready, booted or connected, a hollow dot a simulator that is shut down or a virtual device that is off and a cross a device out of reach, such as one that is disconnected or waits for its authorization.

```text
Android  4
  Name                   Kind       System            State           Identifier
  moto g(8) plus         Device     Android 10        ● Ready         0061296928
  Pixel_10a              Emulator   Android 17        ● Ready         emulator-5554
  Wear OS Large Round    Emulator   Android 16        ○ Off           Wear_Round
  Desktop Head Unit      Head unit  Android Auto 2.1  ○ Off           desktop-head-unit

iOS and iPadOS  4
  Name                   Kind       System            State           Identifier
  My iPad                Device     iPadOS 17.7.11    ● Connected     01e8cc0db08b03c5c05db4ef46578f207eafaea6
  My iPhone              Device     iOS 27.2.1        × Disconnected  00008110-001428CC0CD0401E
  iPad Pro 13-inch (M5)  Simulator  iPadOS 27.2       ● Booted        EA827637-12A4-44AB-9C8B-C2D520433A57
  iPhone 18 Pro          Simulator  iOS 27.2          ○ Shutdown      00393AAE-011E-4955-AAF8-47E109DDD993

visionOS  1
  Name                   Kind       System            State           Identifier
  Apple Vision Pro       Simulator  visionOS 27.0     ○ Shutdown      64216CA0-0915-41A2-B4BD-331C0317472C

watchOS  1
  Name                   Kind       System            State           Identifier
  Apple Watch Series 11  Simulator  watchOS 27.0      ○ Shutdown      5C1F0E7A-3B52-4E4B-9C2B-0B7C1D2E3F40
```

On a terminal narrower than the table, the identifier moves to a line of its own under each row, so it stays whole to copy:

```text
Android  2
  Name            Kind      System      State
  moto g(8) plus  Device    Android 10  ● Ready
    0061296928
```

Result: `devices`, each with `backend`, `identifier`, `name`, `kind`, `system`, `version`, `state` and `targets`, and `problems`, the backends that could not list theirs. The `system` is the one people know the device by, such as `Android`, `iOS`, `iPadOS`, `tvOS` or `visionOS`, and the `version` is empty while the backend cannot read it, such as for an Android device that waits for its authorization.

### sdk build

```sh
haylen sdk build --target <name> [--target <name>...] [--config Debug|Release] [--architecture <name>...] [--dynamic-runtime] [--slices-only] [--output <folder>] [--keep-going]
```

Builds the engine for one or more targets with the engine port that serves them, and installs the SDK that apps build against. It is the command that compiles the engine for apps, and the app commands that build run it themselves for an SDK that is missing or stale. Every target must belong to one port, the configuration is `Release` by default, and the SDK goes to `build/sdk/<port>-<configuration>/` unless `--output` names another folder. Building a target later adds its slice to an SDK of the same engine sources and configuration. With `--dynamic-runtime`, the engine port builds instead the slice of its dynamic runtime, which only the web has: the player of a web editor, which loads the engine parts of plugins, as [loading the engine parts of plugins](../tools/build.md#loading-the-engine-parts-of-plugins) describes. No app build takes that slice, and `plugin package --target web` needs it. With `--slices-only`, the engine port builds the slices without what all of them share, which only the Android port offers: the SDK then lacks the Android libraries and the shader packages of 3D, and no app builds with it until [`sdk join`](#sdk-join) takes them from an SDK that holds them. With `--keep-going`, the build goes on after a failed source, as [`engine build`](#engine-build) describes, and a build that failed still installs no SDK.

| Target | SDK |
| --- | --- |
| `player`, `windows`, `linux`, `server` | The desktop SDK of this machine, with the desktop player, the headless player, the dedicated server, the content tool and the model tool. |
| `macos`, `catalyst`, `ios`, `ios-simulator`, `tvos`, `tvos-simulator`, `visionos`, `visionos-simulator` | The Apple SDK, one slice per system and environment. |
| `android` | The Android SDK, one slice per ABI. |
| `web` | The web SDK. |

Result: the manifest `haylen-sdk.json` of the SDK with its `folder`: `format`, `port`, `portVersion`, `engineVersion`, `revision`, `configuration`, `slices`, `hostTools` and `files`.

### sdk join

```sh
haylen sdk join <folder> [<folder>...] [--output <folder>]
```

Joins SDKs that hold different slices into one SDK, such as SDKs that several machines built side by side with `sdk build --output`. The SDKs must come from one engine port, the same engine sources and the same configuration, no two of them may hold the same slice, and the port must declare the operation `join`, which the Apple and Android ports do. What every slice of the Android SDK shares comes from the first SDK that holds it, so at least one of them must be built without `--slices-only`. The joined SDK goes to `build/sdk/<port>-<configuration>/` unless `--output` names another folder, which cannot be one of the SDKs it joins.

```sh
haylen sdk build --target ios --target ios-simulator --architecture arm64 --output build/slices/ios
haylen sdk build --target tvos --target tvos-simulator --architecture arm64 --output build/slices/tvos
haylen sdk join build/slices/ios build/slices/tvos
```

```sh
haylen sdk build --target android --architecture arm64-v8a --output build/slices/arm64-v8a
haylen sdk build --target android --architecture x86_64 --slices-only --output build/slices/x86_64
haylen sdk join build/slices/arm64-v8a build/slices/x86_64
```

Result: the manifest of the joined SDK with its `folder`, as `sdk build` prints it.

### sdk list

```sh
haylen sdk list
```

Lists the installed SDKs, those under `build/sdk/` and those of the folders that the variable `HAYLEN_SDK_PATH` lists, with their port, configuration, slices and whether they were built from the engine sources of this checkout, and then a group of the slices of each SDK.

```text
SDKs  2
  Folder                     Port           Configuration  Slices  Sources
  build/sdk/android-release  android 0.0.1  Release        1       × Other sources
  build/sdk/web-release      web 0.0.1      Release        1       ● Current

build/sdk/android-release  1
  System   Environment  Linkage  Architectures  Toolchain          From  Graphics APIs
  android  device       static   arm64-v8a      ndk-30.0.16248370  27    vulkan, openGlEs

build/sdk/web-release  1
  System   Environment  Linkage  Architectures  Toolchain          From  Graphics APIs
  web      device       static   wasm32         emscripten-7.0.0   0     webGpu, webGl2
```

An SDK that this version of Haylen cannot use, such as one that an older version built or one whose manifest is damaged, shows with a cross as built by an older Haylen or unreadable, and a group under it says what happened and the command that builds it again. No command stops on such an SDK: it holds no slice that a build takes, like an SDK of other engine sources, so the app commands build its targets again when they need them.

Result: `sdks`, each manifest with its `folder` and `current`, and `unusable`, each SDK that this version cannot use with its `folder`, `readable`, whether its manifest reads at all, and `problem`, the sentence that says what happened and how to build it again.

## Content

The commands of protected releases are explained in the [content guide](../content/content.md). The commands that take `--target` use the content profile of the target, which the targets of one store share.

### content build

```sh
haylen content build [app] --target <name> [--profile <name>] [--previous-release <folder>]
```

Builds the protected release of the app with the content tool of the desktop SDK of this machine. The release carries the shader packages of 3D that the [features of 3D](../3d/rendering.md#features-of-3d) of the app keep, which the tool writes from the SDK of the target as a Release build does, so the command stops with the `haylen sdk build` command to run when no installed SDK holds the target. It follows the last release of the build folder, or the release that `--previous-release` names, so unchanged content keeps its shards. The option `--profile` names the [build profile](../tools/distribution.md#build-profiles) whose plugins the release carries, as for `app build`.

Result: `profile`, `folder`, `shipped` (the part that ships inside the app) and `packs` (each named pack with its folder).

### content verify

```sh
haylen content verify [app] --target <name> [--release <folder>]
```

Authenticates every manifest and chunk of the last release of the profile, or of the release that `--release` names, with the keys of the app.

Result: `release` and `report`, the lines of the report of the content tool.

### content inspect

```sh
haylen content inspect [app] --target <name> [--release <folder>] [--chunks]
```

Shows the manifests, shards and files of a release, and every chunk of every file with `--chunks`.

Result: `release` and `report`.

### content diff

```sh
haylen content diff [app] <earlier> <later>
```

Compares two release folders: the chunks, shards and files that the later one adds, reuses and drops, and what an installed app downloads to reach it.

Result: `earlier`, `later` and `report`.

### content publish

```sh
haylen content publish [app] --target <name> [--profile <name>] [--channel <channel>] --output <folder>
```

Publishes the content of the app as the next generation of a channel of a publication tree, which a content server serves as it is. The content publishers of the tool extensions of the plugins of the app then receive the tree. The option `--profile` names the [build profile](../tools/distribution.md#build-profiles) of the builds that the update is for, so the update carries the content of the plugins of that profile. The channel is the one that `content.updates.channel` of `haylen.json` names, which installed apps follow, or `stable` for an app that names none. The option `--channel` names another one, such as `beta`. The command says which channel it publishes to.

Result: `tree`, `channel`, `profile` and `report`.

### content compact

```sh
haylen content compact [app] <tree> [--keep <count>] [--oldest-build <build>]
```

Removes the manifests of a publication tree that no channel reaches within its last generations, 2 unless `--keep` names another count, and the packs that neither they nor a release of the app name. The releases that `content publish` recorded in the tree stay with every pack that they name. With `--oldest-build`, the releases of app builds before that one leave too, so name the oldest `build` of `haylen.json` that people still play.

Result: `tree` and `report`.

### content keys

```sh
haylen content keys [app] [--rotate]
```

Shows the key IDs and the public signing key of the app, and creates its keys the first time. With `--rotate` it adds a content key for the next builds. It never prints a key.

Result: `folder`, the key folder, and `report`.

## The engine

### engine configure

```sh
haylen engine configure [--config Debug|Release|RelWithDebInfo] [--sanitizer address|thread] [--xcode]
```

Configures the build tree of the engine of this machine under `build/engine/`, with its tests, benchmarks, tools and player, for developing the engine. With `--xcode` the tree uses the Xcode generator of macOS.

Result: `tree`.

### engine build

```sh
haylen engine build [--config] [--sanitizer] [--xcode] [--cmake-target <cmake target>...] [--keep-going]
haylen engine build --compiler gcc [--config]
```

Configures the tree when it needs it and builds every CMake target, or each one that `--cmake-target` names. The option takes CMake targets, so it has a name of its own, and `--target` names the targets of apps and SDKs in every other command.

A build stops soon after its first failed source. With `--keep-going`, which is off by default, it goes on with everything that the failed step does not hold back, so one run reports the errors of every source that it reaches, and the error at the end names each failed source once, or the output of a step that compiles none, such as a shader package. The sources of the engine wait for the shader packages of their tree, so while a package fails, those sources do not compile. The command still fails, and `engine test` then runs no test. The option acts on the trees that Ninja builds, which are those of the engine and of its SDKs on every platform. A tree of Xcode, which `--xcode` and the tests on an Apple device make, and the steps of Gradle in the build of the Android SDK stop as their tools do. The check of GCC always goes on and takes no such option.

With `--compiler gcc` it compiles every source of every target of the engine with the GCC of this Linux machine and warnings as errors instead, in a tree of its own and without linking, as [the check of GCC](../tools/testing.md#the-check-of-gcc) describes. It takes `--config` alone and runs on Linux alone.

Result: `tree` and `targets`, or with `--compiler` `tree`, `compiler` and `configuration`.

### engine test

```sh
haylen engine test [--target <target>] [--config Debug|Release|RelWithDebInfo] [--sanitizer address|thread] [--cmake-target <cmake target>] [--shard <index>/<count>] [--gpu] [--build-only] [--run-only] [--graphics-api <api>] [--device <identifier>] [--browser chrome|firefox|safari] [--dynamic-runtime] [--libraries] [--engine-port] [--gltf] [--shaders] [--require-packages] [--keep-going]
```

Builds and runs the engine tests of this machine by default. The [testing guide](../tools/testing.md#running-the-tests) explains each mode.

| Option | Meaning |
| --- | --- |
| `--target` | The target that the tests build for and run on, with the names of the app commands and `haylen devices`: `macos`, `windows`, `linux`, `web`, `android`, `ios-simulator`, `tvos-simulator`, `visionos-simulator`, `catalyst`, `ios`, `tvos` or `visionos`, this machine by default. |
| `--config` | The configuration of the build tree, `Debug` by default. |
| `--sanitizer` | A tree of its own with AddressSanitizer and UndefinedBehaviorSanitizer, or with ThreadSanitizer. |
| `--cmake-target` | A CMake target that builds before CTest runs, which repeats, every target of the tree by default. |
| `--shard` | Runs one of the equal parts of the engine tests of this machine or of the checks of the web with `--target web`, or of the GPU tests of either or of Android with `--gpu`, such as `2/4`, so several machines run them side by side and together run each test once. |
| `--gpu` | Runs the GPU tests instead of the engine tests. |
| `--build-only` | Builds the engine tests of this machine and runs only those that read their build tree, `LinkJobsTest` and `ObjectPathsTest`, before several machines run the shards of the others with `--run-only`, with `--config`, `--sanitizer` and `--cmake-target`. With `--gpu` and `--target` of an Apple simulator, `catalyst`, `android` or `web`, builds the GPU tests and runs none, on Android for the ABI of the device of `--device`, of the one connected or of the emulator that the tests would start, such as before a Mac that several runs share takes its simulators for the tests, or before several machines run the shards of the web or of Android. On Android it takes `--cmake-target` too, which builds that target of the tree in place of the app, such as `haylen-shader-packages`. |
| `--run-only` | Runs the engine tests of this machine that are built already, besides those that read their build tree, and builds nothing, with `--config`, `--sanitizer` and `--shard`. The machine that built them may be another one, which hands over the files that [the shards of the sanitizers](../tools/testing.md#sanitizers) take, in a checkout at the same path. With `--gpu`, runs the GPU tests of this machine, or of the web or Android with `--target web` or `--target android`, that are built already, and builds nothing. The machine that built them may be another one: Android takes the test app `apk/haylen-gpu-tests.apk` of their tree, the web the folder `bin` of their tree, and a desktop the program `haylen-gpu-tests` with its paths file and the folder `share/haylen/shaders` of the tree, in a checkout at the same path. |
| `--graphics-api` | A name of `core::EnumNames<gpu::Api>` that the GPU tests, the pages of the checks of the web or the proof of glTF use alone. |
| `--device` | The device, simulator or emulator of the target, or the iOS simulator of `--browser safari`, which `haylen devices` lists. |
| `--browser` | The browser of the checks of the web with `--target web`, `chrome` by default, a headless Chrome that runs every check. With `firefox` a headless Firefox and with `safari` Safari of an iOS simulator on a Mac run [the clipboard check](../tools/testing.md#the-clipboard-check-of-the-web), whose outcome their own rules decide, without a shard or the GPU tests, and Safari without `--graphics-api`. |
| `--dynamic-runtime` | With `--target web`, runs [the plugin library check](../tools/testing.md#the-plugin-library-check-of-the-web) instead of the other checks, whose page and whose editor load the engine part of a plugin at run time. The dynamic runtime comes from [`haylen sdk build`](#sdk-build) with `--dynamic-runtime`. |
| `--libraries` | With `--target android`, runs the tests of the Android libraries of the engine instead: the tests of `src/test` on the Java of this machine and the instrumented tests of `src/androidTest` on the device of `--device` or on an emulator that it starts. Gradle installs the test app, runs it and uninstalls it. |
| `--engine-port` | Builds the engine with the test port and plays its app instead. |
| `--shaders` | Runs [the check of the shaders with the compiler of Direct3D](../tools/testing.md#the-check-of-the-shaders-with-direct3d) instead, on Windows, without any other option and without a build of the engine. |
| `--gltf` | Runs [the proof of glTF](../tools/testing.md#the-proof-of-gltf) instead, on this machine, with `--config` and `--graphics-api` alone. Its first run downloads the official sample models of glTF, more than a gigabyte, and their validator into `.tools/`. |
| `--require-packages` | Fails when an engine test or a GPU test skipped since this machine lacks a package that it needs, for a machine that installs [every one](../tools/hardware-testing.md#what-a-linux-machine-needs). A test that skips for a limit of its platform never fails. |
| `--keep-going` | Lets the build before the tests go on after a failed source and name every one at its end, as [`engine build`](#engine-build) describes. A failed build runs no test. |

Result: the build tree with what ran, which depends on what the command ran:

- The engine tests: `tree`, `configuration`, `sanitizer`, `shard` and `skipped`, the tests that skipped in one group for each sentence, with its `reason`, `missingPackage`, which tells whether the machine lacks a package, and its `tests`.
- The GPU tests: `tree`, `graphicsApi` and `skipped`, with the `output` folder of their images everywhere but on this machine. The web adds the `shard`, Android the `abi`, and the Apple simulators, Mac Catalyst and the Apple devices the `target`, the devices with the `device` too.
- The engine tests with `--build-only`: `tree`, `configuration` and `sanitizer`, and the GPU tests with it: `tree` and `target`.
- The checks of the web: `graphicsApi`, `memory` and `shard`.
- The checks of the web in Firefox: `browser` and `graphicsApi`, and in Safari: `browser` and `device`.
- The plugin library check of the web: `site`, `graphicsApi` and `runtimes`, whose `dynamic` and `static` hold the `bytes`, the `compressedBytes` and the `startMilliseconds` of each runtime.
- The tests of the Android libraries: `tree`, `abi` and `reports`.
- The test port: `tree` and `app`.
- The proof of glTF: `tree`, the `graphicsApis` that drew the models, `convertedThroughBlender`, which tells whether this machine has the Blender that checks the conversions, and the `page` with the images.

### engine bench

```sh
haylen engine bench [--suite <suite>] [--graphics-api <api>] [--gpu] [--target <target>] [--device <device>] [--device-farm <device>] [-- <options>]
```

Builds a benchmark in Release and runs it, on this machine by default. The [benchmarks guide](../tools/benchmarks.md) lists the suites and what they measure. The words after `--` are the options of the benchmark itself, which only the `physics2d` suite takes: `--bodies`, `--threads` and `--parallel-bodies`, as [the physics guide](../2d/physics.md#tuning-the-threads) describes.

| Option | Meaning |
| --- | --- |
| `--suite` | The benchmark, `sprites2d` by default. The `sprites2d` and `content` suites run only on a desktop. |
| `--graphics-api` | The graphics API that a benchmark that draws draws through. |
| `--gpu` | Runs a benchmark that draws once on every graphics API of the build. |
| `--target` | Where the benchmark runs: this machine by default, `android`, `ios-simulator`, `ios`, `tvos-simulator` or `tvos`. |
| `--device` | The Android device, the simulator, or the iOS or tvOS device, which `haylen devices` lists. |
| `--device-farm` | The name of a phone of AWS Device Farm, once for each phone, with `--target android` or `ios`. |

Each run prints the rows of the benchmark with their percentiles, and the command ends with the result of every graphics API, where an API whose device cannot start there shows a hollow dot.

```text
Results of the "render2d" benchmark on this machine  3
  Graphics API  Result
  metal         ✓ Ran
  vulkan        ○ Cannot start here
  openGl        ✓ Ran
```

Result: `suite`, `graphicsApis`, the APIs that the benchmark ran on, `results`, the rows of each API, and `target`, with `device` on a phone or an Apple TV. A run on Device Farm gives `suite`, `target`, `devices`, the result of each phone, and `output`, the folder of the files of its jobs.

### engine fuzz

```sh
haylen engine fuzz [--seconds <seconds>] [--llvm <folder>]
```

Builds the fuzzers of the parsers that read hostile bytes with a Clang that links libFuzzer, and runs each one for 60 seconds unless `--seconds` says otherwise. The option `--llvm`, or the variable `HAYLEN_LLVM`, names the `bin` folder of that LLVM.

Result: `tree`, `fuzzers` and `seconds`.

### engine coverage

```sh
haylen engine coverage [--sanitizer address|thread]
```

Measures the coverage of the engine tests with the source-based coverage of LLVM and writes its report.

Result: `tree` and `report`, the path of the HTML report.

### engine format

```sh
haylen engine format [--check]
```

Formats the C, C++ and Objective-C sources with `clang-format` and every Python file of the repository with Ruff. With `--check` it changes nothing and fails on what is not formatted, on a lint problem of Ruff, on a multi-line lambda and on a multi-line raw string of the tests without its `clang-format off` and `on` markers.

Result: `files`, `checked`, `lambdas`, the lambdas without markers, and `rawStrings`, the raw strings of the tests without markers.

### engine tidy

```sh
haylen engine tidy [<path> ...] [--llvm <folder>] [--shard <index>/<count>]
```

Checks the sources of the engine, of its Lua layer and of its host tools, with the headers they include, against the rules of the file `.clang-tidy`, such as the names of types and members, with clang-tidy. Every finding is an error. Without a path it checks every source that this machine compiles, and with paths the ones in those files and folders. The option `--llvm`, or the variable `HAYLEN_LLVM`, names the `bin` folder of the LLVM whose `clang-tidy` runs. The option `--shard` checks one of the equal parts of the sources, such as `2/4`, so several machines check them side by side and together check each one once. The [testing guide](../tools/testing.md#the-rules-of-the-code) lists the rules.

Result: `tree`, `sources`, the number of checked sources, and `shard`, the part that `--shard` named.

### engine examples

```sh
haylen engine examples [<path> ...]
```

Checks that the whole C++ examples of the docs, the ones that bring their `#include` lines, compile against the public headers of the engine, of its Lua layer and of its test kit. It configures the Debug tree of this machine when it needs it and builds nothing of the engine, since the compiler only reads each example. An error names the page and the line of the docs. Without a path it checks every page, and with paths the ones in those files and folders of `docs`. The [testing guide](../tools/testing.md#the-examples-of-the-docs) says how to write an example. The check runs on macOS and Linux.

Result: `tree` and `examples`, the number of checked examples.

### engine contract

```sh
haylen engine contract [--check]
```

Generates the C headers and the C++ layer of the plugin contract and its reference page from the description in `engine/contract/`, formatted with `clang-format`, grows the version of the contract when the description changed and removes the generated files that no entry names. With `--check` it changes nothing and fails on a rule of the description that an entry breaks, on a description that changed without a new version and on a generated file that differs from what the description generates, is missing or comes from no entry. The [guide of the contract](../tools/contract.md) explains the description and its rules.

Result: `version`, the version of the contract, with `written` and `removed`, the files that changed, or with `--check` `files`, the number of generated files. The field `tests` holds the same for the description of the tests in `engine/tests/data/contract/`.

### engine api

```sh
haylen engine api
haylen engine api --check [--whole] [--since <commit>]
```

Keeps the public API that apps and plugins rely on. The list in `engine/api/` holds one fact in each line, such as a function of Lua with its arguments and options, a C++ function with its parameters and defaults, a key of `haylen.json` or of `plugin.json`, a function of the [plugin contract](contract.md) and an option of a command. The API of 3D and of XR stays out, since it still grows.

Without an option, the command adds what is new to the list. With `--check` it writes nothing and fails on a fact that went away or changed, such as a name, an argument, a type or a default, and on something new that a caller has to give, such as a required key. What is new passes. The option `--whole` fails also on what is new and not in the list yet, and `--since` fails when the list itself lost something after a commit, such as `origin/main`.

A fact that has to go stands in `engine/api/except.txt` with a tab and its reason. The command reads the C++ headers with the library of the Clang on the path.

Result: `facts`, the number of facts, with `added` and `written`, the new facts and the files that changed, or with `--check` `unrecorded`, the new facts that the list does not hold yet.

### engine commits

```sh
haylen engine commits <range>
haylen engine commits --message <file>
haylen engine commits --install-hook
```

Checks that commit messages follow the rule of the repository: one short lowercase sentence after a type prefix, `feature`, `fix`, `refactor`, `perf`, `test`, `docs`, `build` or `chore`, such as `feature: add scene loading lifecycle`, with no body and no trailer. It checks the commits of a range of git, such as `origin/main..HEAD`, or with `--message` the message file that git hands the hook `commit-msg`, without the comments and the diff of a verbose commit. It fails with a sentence for each message that breaks the rule. With `--install-hook` it installs the hook `commit-msg` into the folder of hooks of the checkout, which every worktree of the checkout shares, so git checks each new message with `--message` before it records the commit. A different hook of that name stays as it is, with a warning.

Result: `range` and `commits`, the number of commits it checked, with `--message` `message`, and with `--install-hook` `hook`, the path of the hook, or `null` when the checkout keeps a hook of its own.

### engine clean

```sh
haylen engine clean
```

Removes the `build` folder of the checkout: every engine tree, every SDK under `build/sdk/`, the build folders of apps and the logs. The tools in `.tools/` stay.

Result: `removed`, whether there was a folder to remove.

### engine tools

```sh
haylen engine tools [--emscripten]
```

Installs the pinned shader compiler into `.tools/` now instead of at the first build that needs it, and the pinned Emscripten too with `--emscripten`.

Result: the path of each installed tool by its name.

### engine consumers

```sh
haylen engine consumers [--mode subdirectory|cpm|package] [--config Debug|Release] [--sdk <folder>]
```

Builds the consumer project of `engine/tests/consumer`, which adds the engine the way another repository does, through `add_subdirectory`, through CPM, or through `find_package` with an installed SDK, and builds a C++ app without Lua, whose build fails when a program of it holds a symbol of Lua. The ways that add the engine from its sources also run the app on the headless platform, with the application of its sources, until it quits after its first frame. Every way runs a Lua app as a dedicated server, which works with the optional plugins that its project names and fails when its program holds another one. The way `package` also compiles the 2D physics and the 2D navigation of the engine against the headers of the SDK alone and runs them in a dedicated server, which also loads a plugin from a shared library that other compiler options built, with GCC on Linux, as [checking the three ways](../tools/embedding.md#checking-the-three-ways) explains. The option `--mode` repeats, and every way runs without it. The configuration is `Release` by default, and `--sdk` names the SDK folder of `package`. By default it is the installed desktop SDK of this machine in that configuration, which `haylen sdk build --target player` builds, and never the SDK of a device platform that holds a slice of this system too, such as the Apple SDK on a Mac.

Result: `consumers`, the ways that built, and `sdk`.

### engine deliverables

```sh
haylen engine deliverables [--config Debug|Release]
```

Builds everything that ships or serves as an example and that `haylen engine test` does not compile, in this order: every target of the engine tree in `Debug`, with the benchmarks and the starter C++ apps, the SDKs of this machine, of the player and of the web, the consumer project against the SDK, and every sample that holds C++. A C++ sample builds for this machine and for the web, and a Lua sample whose plugin has an engine part builds for the player. The option `--config` names the configuration of the SDKs, `Release` by default, and the consumer project and the samples take the SDK that the command just built. A build goes on after a file that does not compile, and the command goes on after a part that fails, leaves out only the parts that need it, lists every part with its result and its time and then fails with the names of the parts that did not build. [Before a landing](../tools/testing.md#before-a-landing) says when to run it.

Result: `parts`, each with its `name` and its `seconds`.
