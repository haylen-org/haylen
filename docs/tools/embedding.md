# 📎 Embedding the engine

This guide is for C++ developers who add Haylen to a CMake project of their own. The folder `engine/` is a standalone CMake project that other projects use as a library. A project adds it in one of three ways: with `add_subdirectory`, with CPM, or with `find_package(haylen)` against a prebuilt SDK. All three give the targets `haylen::engine`, `haylen::runtime`, `haylen::lua` and `haylen::player` and the same CMake function, and the SDK adds `haylen::native`. This guide covers the three ways, the SDK, the function `haylen_add_app`, protected releases of C++ apps and apps written only in C++. The examples build a C++ app whose package the project stages in `package/` of its build tree, as the tooling stages the package of every app. The [build guide](build.md) covers the toolchains of each platform and the CMake options, and the [Lua guide](../core/lua.md#extending-the-engine-from-c) shows how a C++ project adds Lua modules.

## What a project gets

| Name | Kind | Purpose |
| --- | --- | --- |
| `haylen::engine` | Library target, the alias of `haylen-engine` | The whole C++ API, the core of the engine, which holds nothing of Lua. Its include folder is `engine/include`, and it carries the C++20 requirement to every target that links it, with the options that keep the inline functions that the app shares with the engine the same, the x64 instructions and the rounding of floating point numbers. In browser builds it also carries `-msimd128`, and `-fwasm-exceptions` and `-sSUPPORT_LONGJMP=wasm`, because Lua errors unwind as C++ exceptions and yields jump back to their resume with `longjmp`, both native to WebAssembly. |
| `haylen::runtime` | Library target, the alias of `haylen-runtime` | The player with its service window and launch stack, the platform services, the platform layer, which opens the window, runs the frames and holds the entry point, and the GPU devices, which draw the frames. Linking it turns an executable into a Haylen app, whose sources must define `haylen::core::Application::create()`, `haylen::core::Application::configureProcess`, `haylen::core::AppPlugins::getEntries` with the [plugins that it links in](../core/plugins.md#plugins-of-the-app), `haylen::core::AppPlugins::getBuiltIns` with the [optional built-in plugins](../core/plugins.md#optional-built-in-plugins) that it keeps, `haylen::lua::AppModules::getEntries` with their Lua modules where it runs Lua, and `haylen::platform::AppNativeLibraries::add` with the [native libraries that it links statically](../platform/native.md#static-libraries-on-ios-mac-catalyst-tvos-and-visionos), which the generated projects of the tooling write for every app and [`PLUGINS`](#the-plugins-of-an-app) writes for an app of your project. In a source build it is an object library, so the entry points always reach the final binary. |
| `haylen::lua` | Library target, the alias of `haylen-lua` | The Lua layer: the toolkit of bindings in `engine/lua/include`, the binding of every context, the Lua modules, the runtime of the scripts of an app and the Lua development tools, with the Lua runtime of Varn. It links `haylen::engine`, and only an app that runs Lua links it. |
| `haylen::player` | Object library target, the alias of `haylen-player` | The Lua player, which links `haylen::lua`, the object that defines `haylen::core::Application::create()` with the application that runs `source/main.lua`, and `configureProcess`, which adds no plugin of the process. A Lua app links it, and a C++ app defines the function in its own sources instead, so every app holds exactly one. |
| `haylen::native` | Interface target of the SDK | The headers of the engine, among them those of the plugin contract, with nlohmann/json, for the native libraries and the engine parts of apps and plugins, which link no engine. |
| `haylen_add_app` | CMake function | Builds the binary of an app for the platform of the build, as [haylen_add_app](#haylen_add_app) explains. |

The engine needs CMake 3.28 or newer and a C++20 compiler, and it downloads its dependencies with CPM. When the engine brings CPM itself, as it does under `add_subdirectory`, it keeps the sources in `CPM_SOURCE_CACHE` when that variable is set, and in `.cache/cpm` of the top-level project otherwise.

When the engine is not the top-level project, its player, tests, benchmarks and tools stay off, because their options default to `PROJECT_IS_TOP_LEVEL`. The [CMake options](build.md#cmake-options) of the build guide shape a source build. The ones a project sets most often are `HAYLEN_GRAPHICS_APIS` and `HAYLEN_SHADERC`. With `HAYLEN_SHADERC` empty, the configure downloads the pinned shader compiler, or builds it, as [the shader compiler](build.md#the-shader-compiler) explains.

```sh
cmake -S . -B build -G Ninja -DHAYLEN_GRAPHICS_APIS=vulkan -DHAYLEN_SHADERC=$HOME/tools/haylen-shaderc
```

A project on a Mac sets `CMAKE_OSX_DEPLOYMENT_TARGET` to the [oldest version of the engine](build.md#haylenxcframework) or a newer one, since a build for an older system stops at errors of the C++ library. Without it, the app runs only on the version of macOS that builds it and newer ones.

## add_subdirectory

A project that keeps a Haylen checkout, such as a Git submodule, adds the engine folder directly.

```cmake
cmake_minimum_required(VERSION 3.28...4.4)

project(my-app LANGUAGES C CXX)

add_subdirectory(external/haylen/engine haylen)

haylen_add_app(my-app CPP
  SOURCES src/App.cpp
  PLUGINS
  CONTENT "${CMAKE_CURRENT_BINARY_DIR}/package"
)
```

```sh
cmake -S . -B build -G Ninja
cmake --build build
```

## CPM

With [CPM.cmake](https://github.com/cpm-cmake/CPM.cmake), the engine is a package like any other. The engine sits in the `engine` folder of the repository, so a package fetched from Git names that folder with `SOURCE_SUBDIR`.

```cmake
cmake_minimum_required(VERSION 3.28...4.4)

project(my-app LANGUAGES C CXX)

include(cmake/CPM.cmake)
CPMAddPackage(
  NAME haylen
  GIT_REPOSITORY https://github.com/haylen-org/haylen.git
  GIT_TAG <commit>
  SOURCE_SUBDIR engine
)

haylen_add_app(my-app CPP
  SOURCES src/App.cpp
  PLUGINS
  CONTENT "${CMAKE_CURRENT_BINARY_DIR}/package"
)
```

Take the full hash of a commit of `main` for `<commit>`, so every build of your project gets the same engine. A local checkout works the same way with `CPMAddPackage(NAME haylen SOURCE_DIR "<checkout>/engine")`, which `samples/cpp/embedding` uses. The engine reuses the CPM that the project already included.

## find_package and the SDK

The SDK is a prebuilt engine for one platform, with the GPU devices of its graphics APIs. A project that uses it needs neither the sources of the engine nor `haylen-shaderc`, because the shaders are compiled into it already. Every static library that the engine links, such as the scheduler of Varn and Box2D, is merged into one `haylen` library, which holds nothing of Lua, the runtime into `haylen-runtime`, and the Lua layer with the Lua runtime of Varn and Lua itself into `haylen-lua`, while the Lua player is one object, `haylen-player`. The desktop SDK also merges the [dedicated server](../network/dedicated-server.md) into `haylen-server`, which a server app links instead of the runtime, and GoogleTest into `haylen-test`, which the tests of plugins link through `haylen::test`. The `libraries` of each slice in `haylen-sdk.json` list them with their files.

| Installed path | Contents |
| --- | --- |
| `lib/` | The static libraries `haylen`, `haylen-runtime` and `haylen-lua`, such as `libhaylen.a`, `libhaylen-runtime.a` and `libhaylen-lua.a`, on the desktops `haylen-server` and `haylen-test`, and the object of the Lua player, `haylen-player.o`, or `haylen-player.obj` with MSVC. On Windows, where one library holds at most 4 GB, the folder `lib/haylen/` takes the place of the libraries `haylen` and `haylen-lua`: it holds the parts of the engine and of the Lua layer, the optional plugins and the dependencies, each in a library of its own, and `haylen::engine` and `haylen::lua` link the ones that they need. Linux distributions where `GNUInstallDirs` picks `lib64/` use that folder instead. |
| `lib/cmake/haylen/` | `haylen-config.cmake`, `haylen-config-version.cmake` and `haylen-sdk-headers.cmake` with the digest of the headers, which compiles every source of a project again once an SDK brings other headers. |
| `include/` | The public headers of the engine, of the Lua layer and of the test kit, the generated `haylen/core/Version.hpp`, the headers of nlohmann/json and Lua that they include, and the headers of the data view of Varn, `varn/varn.h` and `varn/dataview/`, with `VarnDataView.h` on Apple platforms. |
| `share/haylen/` | The folder `cmake/` with `haylen-app.cmake`, which defines `haylen_add_app`, and its helper scripts, the folder `platform/` with the web shell and the scripts of the web runtime, the Apple platform files and the Windows manifest, the folder `shaders/` with the shader packages of 3D, the folder `licenses/` with the licenses of what the SDK links, the `AdapterPreferenceExports.cpp` that Windows apps compile in and, on macOS, `Program.cpp`. The SDK of a [port](../platform/ports.md) adds `haylen-port.json` and the CMake file of its app function. |

A project finds the SDK like any installed package:

```cmake
cmake_minimum_required(VERSION 3.28...4.4)

project(my-app LANGUAGES C CXX)

find_package(haylen REQUIRED)

haylen_add_app(my-app CPP
  SOURCES src/App.cpp
  PLUGINS
  CONTENT "${CMAKE_CURRENT_BINARY_DIR}/package"
)
```

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH="$HOME/haylen/build/sdk/desktop-release/macos-arm64"
```

The package config imports `haylen::engine`, `haylen::runtime`, `haylen::lua`, `haylen::player`, `haylen::native` and `haylen::test`, and `haylen::server` on the desktops, and defines `haylen_add_app`. It sets these variables to the values that the SDK was built with:

| Variable | Value |
| --- | --- |
| `HAYLEN_PLATFORM` | The platform, such as `macos`. |
| `HAYLEN_GRAPHICS_APIS` | The graphics APIs whose devices the SDK carries, such as `vulkan;openGl`. |
| `HAYLEN_DESKTOP` | Whether the platform is a desktop. |
| `HAYLEN_SHADERS_DIR` | The folder of the shader packages of 3D, which an [app that draws in 3D](#the-shaders-of-3d) carries. |
| `HAYLEN_PORT_PLATFORM`, `HAYLEN_PORT_CAPABILITIES`, `HAYLEN_PORT_APP_FUNCTION` | The platform, the capabilities and the app function of the port that built the SDK, or empty for a platform of the repository. |

Its version file accepts requests for the same major and minor version.

### Building the SDK

The command `haylen sdk build` builds every SDK, as the [build guide](build.md#engine-sdks) describes. Each slice of an SDK holds its CMake package under its own folder, which the `cmake` file of the slice in `haylen-sdk.json` names, so a project points `CMAKE_PREFIX_PATH` at the folder of its slice:

| Command | Folder of the CMake package |
| --- | --- |
| `haylen sdk build --target player` on macOS, `--target windows` on Windows, `--target linux` on Linux | `build/sdk/desktop-<config>/<system>-<architecture>`, such as `macos-arm64`. |
| `haylen sdk build --target web` | `build/sdk/web-<config>/web-wasm32`, for a project that Emscripten's `emcmake` configures. |
| `haylen sdk build --target android` | `build/sdk/android-<config>/abis/<abi>`, for a project that the NDK toolchain configures. |

The Apple SDK holds `Haylen.xcframework` and `HaylenLua.xcframework` for the Xcode projects of apps, and only the CMake package of native libraries. Xcode builds every app of iOS, Mac Catalyst, tvOS and visionOS from the Apple project of the tooling, so a CMake project builds none of them, as [haylen_add_app](#haylen_add_app) explains.

### Checking the three ways

The command `haylen engine consumers` builds `engine/tests/consumer`. That is a CMake project of its own with a small C++ app and a small Lua app, which adds the engine the way another repository does. It builds once for every way that `--mode` names, or for all three without it:

| Way | How the project adds the engine |
| --- | --- |
| `subdirectory` | With `add_subdirectory`. |
| `cpm` | With `CPMAddPackage`. |
| `package` | With `find_package`, through `haylen_DIR` set to the CMake package of the slice of this machine, in the SDK that `--sdk` names, or else the installed SDK of the current engine sources that holds a slice of this machine. |

```sh
haylen engine consumers
haylen engine consumers --mode subdirectory --mode cpm
haylen engine consumers --mode package --config Release
```

The project reads the way from its cache variable `HAYLEN_CONSUMER_MODE`. Each way builds in `build/engine/consumers/<mode>-<config>`, in the `Release` configuration by default, which the SDK of `package` matches. The `subdirectory` and `cpm` ways share the dependency cache and the shader compiler of the engine builds. The C++ app of the project runs no Lua, and its build fails when one of its programs holds a symbol of the Lua API, which `nm` lists, or the map of the linker of MSVC. The `subdirectory` and `cpm` ways also build that app as a program of the headless player, `haylen::headless-player`, with the application of its own sources, and run it on the headless platform with the launch argument `--quit`, which makes the app quit once it drew its first frame. The Lua app names the 3D navigation and its backend in `PLUGINS`. The command runs it in every way as a dedicated server, whose script finds a path around a wall and fails when the program holds a plugin that the project does not name. The command builds for this machine only. The `linux-apps` and `windows-apps` jobs of [continuous integration](testing.md#continuous-integration) run the `package` way on Linux and Windows, and `linux-source-apps` runs the `subdirectory` way.

The `package` way also proves that a plugin outside the repository can do what a built-in one does. The project compiles two optional plugins of the engine on its own: the 2D physics, `haylen.physics2d`, and the 2D navigation, `haylen.navigation2d` with its backend `haylen.navigation2d.delaunay`. Each one compiles in a folder of the build that holds the sources of that plugin and the headers that both dimensions of its subject share, against the headers of the installed SDK. So a source that includes a private header of another part of the engine stops the build.

The app `PluginsApp.cpp` links both libraries whole, in place of the ones of the SDK. The link fails when the SDK brings one of their objects too. The backend `haylen.physics2d.box2d` comes from the SDK, since only the engine compiles against Box2D. The app is a [dedicated server](../network/dedicated-server.md), which the SDK of the desktops holds and which plays without a window. Its scene finds a path around a wall and drops a ball on a floor. It quits once the ball rests there, and anything else ends the server with an error and fails the command.

The server also loads a plugin that comes as a shared library, as a closed plugin does. The project `engine/tests/consumer/library` compiles it from the headers of the SDK alone, with other compiler options than the SDK has:

- It builds in the other configuration, `Debug` for a `Release` SDK. On Windows that is another runtime library with a heap of its own.
- On Linux, GCC compiles it, while Clang compiles the SDK. Install GCC with `apt install gcc g++`.

The plugin adds a backend of 2D navigation through the [plugin contract](../core/plugins.md). The scene bakes a mesh with it, reads a path and reads the sentence of an error that the library throws, and the library frees the mesh that it made. A second mesh then tells the scene whether the first one came back.

## haylen_add_app

The file `engine/cmake/haylen-app.cmake` defines the function that builds the binary of an app for the platform of the build, Lua or C++, against the engine of an installed SDK or of a source tree. The generated projects of the desktop, Android and web backends build their apps with it.

```cmake
haylen_add_app(<target> LUA|CPP [WITH_LUA] [CONSOLE] [SERVER] [SOURCES <files>...] [PLUGINS <ids>...] [CONTENT <folder>] [BOOTSTRAP <file>] [WEB_SHELL <file>])
```

| Argument | Meaning |
| --- | --- |
| `<target>` | The name of the executable, or of the shared library on Android. |
| `LUA` | The app runs its Lua modules in the player of the engine. The function links `haylen::player`, whose application runs `source/main.lua`, so a Lua app takes no `SOURCES`. |
| `CPP` | The app compiles `SOURCES`, which define the functions that [the runtime asks of an app](#what-a-project-gets), as [an app written in C++](#an-app-written-in-c) shows. The function never links the player, so every app holds exactly one application, and without `WITH_LUA` it links nothing of Lua. |
| `WITH_LUA` | A C++ app whose application runs Lua. The function links the Lua layer `haylen::lua`, as the `cpp.lua` of `haylen.json` asks the backends to. |
| `CONSOLE` | A Windows app in the console subsystem, which opens a console with the app and starts at the same entry point of the runtime, as `platforms.windows.console` of `haylen.json` asks the desktop backend to. The other systems ignore it. |
| `SERVER` | The app builds as a [dedicated server](../network/dedicated-server.md), a console program that links `haylen::server` instead of `haylen::runtime` and plays the app at a fixed tick rate without a window, a GPU or an audio device. Only the engine of the desktops holds the server, so the configure stops with a sentence that says so on any other platform. |
| `SOURCES` | The source files of a C++ app, such as its application and the native handlers of the platform bridge. |
| `PLUGINS` | The ids of the [optional built-in plugins](../core/plugins.md#optional-built-in-plugins) that the app links, or none, from which the function writes the lists that the engine asks of a program, as [the plugins of an app](#the-plugins-of-an-app) explains. |
| `CONTENT` | The folder that the app ships: the staged package of a Debug build, which holds `haylen.json`, `source/`, `content/` and the `plugin.json`, `source/` and `content/` of every plugin, or the protected release of a Release build. The tooling prepares it, and a project that builds the app itself stages it next to its build, as `samples/cpp/embedding` does. Every app needs it, besides a Debug build for the web whose page hands over the package, such as through `Module.haylen.packageData`. |
| `BOOTSTRAP` | The bootstrap source that the content tool writes for a protected release, which the binary compiles in to open the release. It makes the build a release build without symbols, as [protected releases](#protected-releases) describes. |
| `WEB_SHELL` | The HTML shell of the browser build. The default is `engine/platform/web/shell.html`, whose splash, the splash of the engine in `haylen-splash.css` and `haylen-splash.js`, shows the engine logo, a progress bar and the loading text with its percentage. A copy of it with other values of the variables of the splash in a style after the link of `haylen-splash.css` restyles the splash, as the [build guide](build.md#files-of-a-web-build) describes. |

The function maps the folders of the machine in the compiles of the app, as the engine maps its own, so the binary and its symbols name no folder of the machine that built them: the headers of an installed SDK, which the CMake package names in `HAYLEN_SDK_DIR`, as `sdk/`, the files of the engine that it compiles as `engine/`, the project as `app/`, its build tree as `build/` and the folder of each compile as `.`, as [paths in objects](build.md#paths-in-objects) describes. A project whose sources lie outside its own folder names that folder in `HAYLEN_APP_SOURCE_DIR` before the call, which the projects that the tooling generates set to the folder of the app, and its files take `app/` too. MSVC has no such option.

The configure stops with a clear sentence for an unknown argument, both or neither of `LUA` and `CPP`, `WITH_LUA` for a Lua app, sources of a Lua app, a C++ app without sources, a plugin in `PLUGINS` that the engine does not hold or whose base it leaves out, an argument without its value, such as one through a variable that is not set, a `CONTENT`, `BOOTSTRAP` or `WEB_SHELL` that does not exist, a `BOOTSTRAP` whose `CONTENT` is no protected release, and a protected release without its `BOOTSTRAP`. Relative paths count from the folder of the `CMakeLists.txt` that calls the function.

The function links `haylen::runtime`, or `haylen::server` for a server, which brings the system libraries of the platform. On macOS those are the system frameworks of `HAYLEN_APPLE_FRAMEWORKS_MACOS` in `engine/cmake/haylen-app.cmake`, and the Apple SDK publishes the lists of every Apple platform in `haylen-apple.json` for the Xcode projects of apps. On macOS the function also adds `Program.cpp`, whose `main` enters the runtime through `haylen_main`, because the SDL platform layer leaves `main` to the app there, while a server takes its `main` from `haylen::server` on every desktop.

Xcode builds the apps of macOS, iOS, tvOS, visionOS and Mac Catalyst from the Apple project of the tooling, so the function builds only plain macOS executables on Apple platforms, such as those of the CMake projects that consume the engine, and stops with a sentence that says so for any other Apple platform.

| Platform | What the build makes | Where the runtime opens the content |
| --- | --- | --- |
| Windows, Linux, macOS | An executable in `bin/<target>/` of the build tree. After every build, `bin/<target>/app` links to the staged package of a Debug build, as a junction on Windows and a symbolic link elsewhere, so files that the tooling stages again show up without a build, and holds a copy of the protected release of a Release build, which every build replaces once the release changed. Windows builds are apps of the Windows subsystem, and the debugger of Visual Studio starts in their folder. | `app/` next to the executable. |
| Web | The page `<target>.html` with the shell. A Debug build with `CONTENT` preloads the package at `/app` with `--preload-file` into `<target>.data`, one without it downloads only the package that the page hands over, and a release build copies its release into `app/` next to the page, whose page downloads the manifests and the app domain before the app starts and streams the rest by range into the [content store of the browser](../content/content.md#the-web). | `/app` in the virtual file system, unless the page hands over another package. |
| Android | The shared library `bin/<target>/lib<target>.so`, which `HaylenActivity` loads. The Gradle project of the app takes the content into the APK assets. | The folder `app/` of the APK assets. |
| A port | What the function that `APP_FUNCTION` of the [port](../platform/ports.md) names builds, from the sources, the libraries and the content of the app. | Where the runtime of the port opens it. |

A Debug build opens the package that the first argument of its command line names instead of the bundled one, while a build with a `BOOTSTRAP` plays only its own release, as the [distribution guide](distribution.md#development-mode) explains.

### The plugins of an app

The engine asks the program of every app for lists: the engine parts of its plugins, the [optional built-in plugins](../core/plugins.md#optional-built-in-plugins) that it keeps with their Lua modules, and the native libraries that it links statically. With `PLUGINS`, the function writes them. It names each optional plugin by its id, together with the ones that it builds on, and `PLUGINS` alone names none:

```cmake
haylen_add_app(my-game LUA
  CONTENT "${CMAKE_CURRENT_BINARY_DIR}/package"
  PLUGINS haylen.gltf haylen.animation3d haylen.graphics3d
)
```

The scripts of this app require `haylen.graphics3d`, `haylen.animation3d` and `haylen.gltf`, and its program links nothing of the other optional plugins. The `engine` section of `haylen.json` still picks among the plugins that the program holds.

A project that links engine parts or native libraries of its own leaves `PLUGINS` out and defines the functions in its sources, as [an app written in C++](#an-app-written-in-c) shows. A Lua app takes such a source with `target_sources`. An app that does neither stops at the link, which then misses `haylen::core::AppPlugins::getBuiltIns()`.

### The shaders of 3D

An app that draws in 3D carries shader packages in the folder `haylen-shaders` of its package. An app of 2D needs none, since the engine embeds the shaders of 2D. When `PLUGINS` names `haylen.graphics3d` and the package holds none, a build that is no release puts the full packages of the engine next to the staged package, in the build tree alone. A release configuration, such as `Release` or `RelWithDebInfo`, stops instead, since the full packages hold every variant, and names the command that writes the ones that the `graphics3d.features` of `haylen.json` keep:

```sh
haylen-content shaders --app build/package --sdk "$sdk/share/haylen/shaders" --output build/package
```

On Android, where Gradle packs the content, the project puts the packages into it with the same command. The variable `HAYLEN_SHADERS_DIR` names the full packages.

### Windows

C++ apps and the programs of the SDK, its players and its host tools, embed `engine/platform/windows/haylen.manifest`, the application manifest of the engine. The function `haylen_add_app` adds it to the sources of every Windows target, and the SDK installs it with the other platform files. It selects three things:

- Windows 10 and 11, which share one entry of the manifest, as the systems the app supports, so Windows gives the process their behavior, such as the layered child windows that fade the [native views](../ui/native-views.md#windows-and-linux) of plugins, which Windows allows only to an app that declares Windows 8 or later.
- Version 6 of the Common Controls, which gives the task dialogs and the controls that native libraries show, such as those of [plugins](../platform/plugins.md), the current look of Windows.
- UTF-8 as the code page of the process, since the engine keeps every text and path in UTF-8.

The Windows project that the desktop backend generates embeds the same manifest through `haylen_add_app`, for Lua and C++ apps alike. Linux apps load GIO for the theme at run time, where the system has it, so building needs none.

### Protected releases

A Release build ships the [protected release](../content/content.md) of the app instead of the package as it is. The tooling builds it with the content tool of the host and the keys of the app from its [key folder](../content/content.md#key-folders), writes the bootstrap of the app next to it and hands both to the function, the release in `CONTENT` and the bootstrap in `BOOTSTRAP`. So a C++ app and a Lua app read their content through the same code, and CMake never builds a release itself.

A build with a `BOOTSTRAP` also builds without symbols, which stay in `symbols/<target>/` of the build tree for crash reports. The sources of the app compile with the file and line of each instruction, as the engine of the Release SDKs does, so the symbols resolve the frames of the app and of the engine:

- Linux links with `--gc-sections` and ships stripped. The symbols stay in a `.debug` file, which the binary names in its debug link.
- Android links with `--gc-sections` and exports only the entry points of Java and GameActivity. The folder keeps the library as it links, and Gradle strips the library that it packs.
- Windows links with `/DEBUG /OPT:REF /OPT:ICF` and keeps the PDB in that folder.
- macOS links with dead code stripping, and the linker keeps the objects of link-time optimization where `dsymutil` reads them. The executable leaves its symbols in a dSYM, `<target>.dSYM`, and ships stripped.
- The web keeps the source map and the symbol map of Emscripten in that folder and drops the address of the source map from the module, and it minifies the scripts next to the page: the splash, the processor of the audio output, the worker of the content store, and the page side and the worker of the Worker mode.

## An app written in C++

A C++ app is an app like any other, whose `haylen.json` names its kind and its sources. The command `haylen app new <folder> --kind cpp` creates one with `src/App.cpp` and the local plugin `app` in `plugins/app/` with the native code of every platform, and with no CMake project or platform project of its own. Every backend generates the project of its target and compiles the sources of the app against the SDK of that target, so a C++ app goes through the same backends, plugins and checks as a Lua app, and its builds never compile the engine.

```json
{
    "name": "My Game",
    "identifier": "com.example.mygame",
    "kind": "cpp",
    "cpp": {
        "sources": ["src"],
        "includeDirectories": ["include"],
        "definitions": ["MY_GAME_TRACE=1"]
    }
}
```

The key `sources` lists the folders and files of C, C++, Objective-C and Objective-C++ sources, relative to the app folder, which define `haylen::core::Application::create()` and `haylen::core::Application::configureProcess`. The keys `includeDirectories` and `definitions` are optional. Without `--target`, `haylen app run <folder>` builds a C++ app for this machine, with the target `macos`, `windows` or `linux`, and `--target` builds it for any other target, as the [distribution guide](distribution.md) describes.

```sh
haylen app new ~/apps/my-game --kind cpp
haylen app run ~/apps/my-game
haylen app run ~/apps/my-game --target ios-simulator
```

The sample [Haylen Marble](../../samples/cpp/marble-isles/README.md) in `samples/cpp/marble-isles` is a whole game in C++ to read: 3D scenes with physics, shaders and particles, menus, sounds, saved progress and two plugins of the app, in small classes with one job each.

The sample `samples/cpp/embedding` shows both sides of a C++ app. Its `haylen.json` names it `cpp` with its `src/` sources, so `haylen app run samples/cpp/embedding` builds it through the backends like any app. Its `CMakeLists.txt` is a CMake project of its own, which the tooling never reads, and which adds the engine from the checkout that `HAYLEN_ENGINE_SOURCE` names, in the way that its cache variable `CPP_EMBEDDING_MODE` picks: `subdirectory`, `cpm` or `package`. That project builds the app with the `CPP` option of `haylen_add_app`:

```cmake
set(package "${CMAKE_CURRENT_BINARY_DIR}/package")
file(REMOVE_RECURSE "${package}")
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/haylen.json" "${CMAKE_CURRENT_SOURCE_DIR}/content" DESTINATION "${package}")

haylen_add_app(main CPP
  SOURCES src/EmbeddingApp.cpp
  PLUGINS
  CONTENT "${package}"
)
```

```sh
cmake -S samples/cpp/embedding -B build/embedding -G Ninja
cmake --build build/embedding
```

The project stages its package in `package/` of its build tree, with `haylen.json` and `content/` alone, since the application never runs Lua, so `CMakeLists.txt` and `src/` never ship. The file `src/EmbeddingApp.cpp` defines the application in a namespace of the project, with the scene that it pushes nested inside it, `Application::create()` and `Application::configureProcess`. Its scene draws the symbol of Haylen with a comet of dots that circles it, under a title. A smaller application of the same shape draws a square that circles the middle of the safe area, with every definition that a CMake project of its own needs in one file:

```cpp
namespace embedding {

// An app of its own project that runs the whole engine: its scene draws a square that circles the middle of the safe area.
class EmbeddingApp final : public haylen::core::Application {
  public:
    void start(haylen::core::Engine& engine) override {
        engine.getService<haylen::core::SceneManager>().push(std::make_shared<OrbitScene>());
    }

  private:
    class OrbitScene final : public haylen::core::Scene {
      public:
        void update(haylen::core::Engine&, float deltaSeconds) override {
            angle += deltaSeconds;
        }

        void ui(haylen::core::Engine& engine) override {
            haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
            const haylen::math::Rect2D safe = engine.getService<haylen::graphics::Viewport>().getSafeRect();
            const haylen::math::Vec2 center = safe.getCenter() + haylen::math::Vec2{std::cos(angle), std::sin(angle)} * 200.0F;
            renderer.beginScreen();
            renderer.drawRect(haylen::math::Rect2D::fromCenter(center, {96.0F, 96.0F}), haylen::math::Color::fromHex(0xF2B84BFFU));
            renderer.drawText(*engine.getService<haylen::text::FontLibrary>().getDefaultFont(), "Haylen from a C++ project", safe.getMin() + haylen::math::Vec2{48.0F, 48.0F}, {.size = 48.0F});
        }

      private:
        float angle = 0.0F;
    };
};

} // namespace embedding

std::unique_ptr<haylen::core::Application> haylen::core::Application::create() {
    return std::make_unique<embedding::EmbeddingApp>();
}

void haylen::core::Application::configureProcess(haylen::core::PluginSet&) {}

std::span<const haylen::core::AppPlugins::Entry> haylen::core::AppPlugins::getEntries() {
    return {};
}

std::span<const haylen::core::AppPlugins::BuiltIn> haylen::core::AppPlugins::getBuiltIns() {
    return {};
}

void haylen::platform::AppNativeLibraries::add(haylen::platform::NativeLibraries&) {}
```

The application links no plugin and no native library, so its lists are empty, and `PLUGINS` without an id writes the same ones. An app that draws in 3D or uses physics names the [optional built-in plugins](../core/plugins.md#optional-built-in-plugins) that it keeps.

The class `core::Application` has these hooks:

- The static `configureProcess(PluginSet&)`, which the sources define next to `create`, adds the plugins of the process, which start once before the first engine and outlive every engine, and adds nothing in most apps.
- `configurePlugins(PluginSet&)` changes the plugin set of each engine before any plugin starts: it adds the plugins of the app after the plugins of the engine, removes built-ins and chooses the provider of a service. The definitions of the plugins name the sections of `haylen.json` that they read, which `AppConfig::sections` keeps as `haylen.json` wrote them, and the engine refuses every other key that it does not read.
- `configure(AppConfig&)` runs before the window exists, may change the configuration read from `haylen.json` and reads the sections of the app, whose errors fail the app with their reason.
- `start(Engine&)` runs once the engine is ready.
- `prepareDevelopment(DevelopmentSession&)` gives a development session what the scripts of the app bring to it, such as a debugger, before any app of the session plays. An app without scripts leaves it out.
- `stop(Engine&)` runs when the app ends.

The class `core::Engine` gives access to every service, such as `getFrameComposer()`, `getAssets()`, `getJobs()` and `getPlatform()`, and to every plugin and the services it provides through the class of the service with `getService`, such as the scene stack of `getService<haylen::core::SceneManager>()`, the timers of `getService<haylen::core::TimerScheduler>()`, the tweens of `getService<haylen::core::TweenManager>()`, the input of `getService<haylen::input::Input>()`, the 2D renderer of `getService<haylen::graphics2d::Renderer2D>()` and the mixer of `getService<haylen::audio::Audio>().getMixer()`. A `core::Scene` has the same callbacks as a Lua scene. A C++ app links nothing of Lua unless the key `lua` of its `cpp` section is `true`, which links the Lua layer, and then it runs Lua by delegating to a `lua::Application`, as the [Lua guide](../core/lua.md#extending-the-engine-from-c) shows. The [distribution guide](distribution.md#c-apps-and-lua) lists what a C++ app has without Lua and with it.

## Plugins of an app

A C++ app extends the engine with plugins of its own, through the plugin contract of the built-in plugins and its face of C++, `haylen::core::Plugin`. The [plugins guide](../core/plugins.md) describes the definition, the stages, the services and the scopes of a plugin, and [adding a plugin](../core/architecture.md#adding-a-plugin) shows how an application adds one and finds it again.

A plugin is the place for native code that a C++ app compiles itself:

- A C++ SDK, started once in `startProcess` by a plugin of the process and pumped from a hook of `haylen.stage.update`.
- Handlers of the platform bridge, added in `start` with `engine.getPlatform().addHandler`.
- A Lua module, a `lua::Module` that installs it with the binding toolkit. Its `Binding::preload` adds the module to the Varn runtime of the engine, and refuses a name that a module of Varn or another module of the engine already has.

The [Lua guide](../core/lua.md#extending-the-engine-from-c) has a complete plugin with a Lua module and the application that adds it. The [native code guide](../platform/native.md) compares plugins with the platform bridge and with native libraries called through FFI, which a Lua app reaches too.
