# 🔨 Building Haylen

This guide is for people who build the engine itself. It explains the command `haylen` and the Python package behind it, what each target needs, the tools that the command downloads, the engine SDKs and the engine ports that build them, the build trees, the engine commands, the CMake options, the dependencies with their patches, the desktop player and the web runtime. Other guides cover the rest: the [command reference](../reference/commands.md) lists every command with its options and its result, the [distribution guide](distribution.md) covers apps and their targets, the [testing guide](testing.md) covers tests and continuous integration, and the [embedding guide](embedding.md) covers projects that add the engine with CMake.

## The command haylen

The command `haylen` is the one entry point for every task of the engine and its apps. It is the Python package `tools/haylen`, which [uv](https://docs.astral.sh/uv) runs. The file `pyproject.toml` at the root of the repository declares the package, its dependencies, its entry point and its development tools, `uv.lock` pins every package to an exact version and hash, and `.python-version` names the Python that the package runs on. So uv is the only thing the tooling needs on a machine. It installs that Python and the locked packages into `.venv` the first time a command runs, and never touches the Python of the system.

The file `haylen` runs the command on macOS and Linux, and `haylen.cmd` runs it on Windows. Each one only runs `uv run --project <root> --frozen haylen` with every argument, from any folder and through a link, and stops with a sentence that says how to install uv when it is missing. Put the root of the repository on `PATH`, and every command below is `haylen <command>`.

```sh
export PATH="$HOME/path/to/haylen:$PATH"
haylen --version
haylen doctor
haylen app run --help
```

### Options of every command

Every command takes three options, before or after its words:

| Option | Meaning |
| --- | --- |
| `--verbose` | Prints the commands after `$` and the whole output of every tool, which the command otherwise keeps in its log. |
| `--json` | Prints the result of the command as one JSON document on the standard output, and its steps and the output of the tools that it prints, such as with `--verbose`, on the error output, so the standard output holds the document alone, for continuous integration and editors. |
| `--jobs` | The parallel jobs of the builds, one less than the processors of this machine by default. |

With `--json`, a command that succeeds prints `{"ok": true, "result": {...}}`, whose result the [command reference](../reference/commands.md) describes for each command. A command that fails prints `{"ok": false, "error": {...}}` and exits with the code 1. The error holds its `code`, such as `incompatibleSdk`, `missingToolchain`, `unsupportedTarget`, `invalidManifest`, `invalidContribution`, `invalidAssetId`, `buildFailed`, `shaderFailed`, for a shader that does not compile, or `fileAccess`, for a file that the system does not let the command read or write, its `message`, and, when it has them, its `origin`, the manifest or plugin it comes from, and its `details`, the output of the tool that failed. A command line that no command takes, such as one with an unknown option or without a value that the command needs, fails the same way with the code `invalidOption` and exits with the code 2.

```sh
haylen --json sdk list
```

### What the commands print

Each step prints a title after `==>`. Successes, warnings after `Warning:` and errors after `Error:` follow. The tools that a command runs, such as CMake, Ninja, `xcodebuild` and Gradle, write their whole output to the log of the command, which `build/logs` names after the words of the command, such as `build/logs/app-run.log`. Every run of a command starts its log again. Meanwhile a terminal shows the latest line of the tool in place under the step, in a dim color. A line longer than the terminal is wide loses its middle to an ellipsis, so its start and its end, such as the file that the tool works on, stay visible. The cut falls between whole graphemes, the characters that a person sees, so an accent or an emoji that joins several characters never splits around the ellipsis.

When a tool fails, the command prints its last 60 lines and the path of the log. Some output always prints, because you read it: the log of the app that runs, the results of tests and benchmarks and the coverage report. While an app runs, `app run` shows its summary and the keys that act on it, as the [distribution guide](distribution.md) describes.

An error is one block with the cause and what to do. The output of the tool that failed follows it, when there is one. The command then exits with the code 1, or with the code 2 when it does not take its command line, without a Python traceback. Only an unexpected failure prints a traceback. Ctrl+C stops a command with the code 130.

```text
==> Preparing the site build/apps/my-game-70da5b67/web-debug/project
==> Serving build/apps/my-game-70da5b67/web-debug/products at http://127.0.0.1:8000/
```

A command that lists or sums up something prints groups and tables. A group is a bold title with its count after it, and a blank line sets it apart. A table has a row of dim titles and its columns line up. An empty cell shows a dash. A sign in front of a state or a result tells it at a glance, and every success starts with a check.

| Sign | Color | Meaning |
| --- | --- | --- |
| `●` | Green | Ready, booted or connected. |
| `○` | Dim | Off, or not built yet, such as a simulator that is shut down or a target without its SDK. |
| `×` | Yellow | Out of reach, such as a disconnected device or a target of another host. |
| `✓` | Green | Passed or done. |
| `✗` | Red | Failed, or a problem. |

An output whose encoding lacks these symbols, such as a console of an old code page of Windows, shows `*`, `o`, `x`, `+` and `x` in their place, and `-` for an empty cell.

A table that is wider than the terminal shrinks some of its columns. A name wraps between its words, and a path loses its middle to an ellipsis. An identifier that you copy, such as the one that `--device` takes, never shrinks. When the table still does not fit, the identifier moves to a line of its own under its row. Output to a file or a pipe keeps every column whole.

```text
Android  2
  Name            Kind      System      State    Identifier
  moto g(8) plus  Device    Android 10  ● Ready  0061296928
  Pixel_10a       Emulator  Android 17  ● Ready  emulator-5554
```

On a terminal, titles are bold after a blue `==>`, commands are dim, successes start with a green check, warnings are yellow and errors are red. Reserved expressions, such as commands, options, keys and values, show in a soft teal without the double quotes that mark them in plain text. Only URLs are underlined, since terminals open them. Paths print bare, with no style. Color follows the usual rules of terminals:

- The variable `NO_COLOR` with any value turns color off. The groups, tables and signs keep their structure as plain text.
- The variable `FORCE_COLOR` turns it on when the output is not a terminal, such as a log of continuous integration.
- Without either, the output has color only on a terminal whose `TERM` is not `dumb`.
- On Windows, the command turns on the escape sequences of the console it writes to.

### The package of the tooling

The package `tools/haylen` holds layers that depend on each other in one direction. A module imports only its own package and the packages of the layers below it, and a backend never imports another backend, so what several backends share lies in a layer below them. The layers, from the lowest up:

| Layer | What it holds |
| --- | --- |
| `core/` | What every part uses and that knows no platform: the terminal that prints every command, the processes of the tools it runs, the clock that bounds its waits, which the tests replace, the context that every part shares, the typed errors, the folders of the checkout and the JSON Schema checks. |
| `model/` | The values that the layers and the extensions exchange: `haylen.json`, `plugin.json` and their parts, the one `Target` that the `AppTarget` of a backend and the `EngineTarget` of an engine port both hold, the `Capability` values of what a system lets apps do, the `Operation` values of what a backend or a port does, the descriptions of the extensions, the SDK manifest with its slices, the contribution types and values, the requests and the products of each operation, and the reports. |
| `contract/`, `toolchains/` | The generator of the plugin contract, and each tool that more than one backend or the checks of the engine run, how to find it and how to download it when the tooling brings it. A tool that one backend alone runs, such as XcodeGen or bundletool, lies in the folder of that backend. |
| `cmake/` | The CMake trees of apps and of the engine, and the toolchain that configured each tree. |
| `extensions/` | The contracts `PlatformBackend` and `EnginePort`, their versions and the registry that finds them. |
| `native/` | The native libraries of the desktops, xcframeworks, ELF files, symbol maps and the maps of the folders of the machine that the compiles of apps write. |
| `sdk/`, `shaders/` | The installed SDKs, their builds and the choice of the slice of each target, and the shaders of apps. |
| `resolution/` | The resolution of an app into an immutable project for one target: its plugins with `haylen.lock`, the merge of their contributions and the static linking of native libraries. |
| `content/` | Protected releases, their keys, the content tool, and the model tool, which prepares the textures and models of apps and bakes booleans, collision hulls, fractures, impostors, lightmaps, navigation meshes and vertex animations. |
| `pipeline/` | The one pipeline of prepare, build, verify, run, package, sign, the UI tests and the start checks, with the preparation of generated projects, the generic verification and what the UI tests of every backend share, such as the runs on AWS Device Farm. |
| `development/` | The development server of runs. |
| `engine/` | The trees, tests, benchmarks, fuzzers, coverage and format of the engine itself, with what its checks share with the backends, such as the headless browser of the web and the Android device of a test run. No module of it imports a backend. |
| `platforms/` | One folder per backend, `apple`, `android`, `desktop`, `player`, `server` and `web`, each in the shape that [the shape of a backend](#the-shape-of-a-backend) describes. |
| `scaffold/` | The app and the plugin that `app new` and `plugin new` create. |
| `cli/` | The command line: the tree of commands, their options and the printing of results. |

Every native tool runs through the `Process` of the context, and every wait takes its time from its `Clock`. A tool whose output the developer reads streams it, any other tool writes into the log of the command, and a check reads what a tool answers through `attempt`, which returns its exit status with its output. A long-running child, such as an app, a log stream, an emulator or a browser, starts through `spawn`, which returns a `Child` whose waits all have a bound, and a command that cleans up as a run ends, such as the uninstall of the app that the run installed, runs through `settle`, which never raises, so it never hides how the run ended, and warns with the reason and the sentence that names what stays and how to remove it. A tool or a child that passes its bound is stopped with a sentence that names it.

```python
answer = self.context.process.attempt(["xcrun", "simctl", "terminate", udid, identifier], seconds=30)
log = self.context.process.spawn(["adb", "-s", serial, "logcat"], output=file)
log.stop(10)
```

The package `schemas/` holds the JSON Schemas of `haylen.json`, `plugin.json`, `haylen-sdk.json`, `haylen-engine-part.json`, the theme files of the UI and the description of the [plugin contract](contract.md), and no code. Only the command line discovers the installed backends and engine ports, and every other part receives the registry or what it found, such as the content tool of this machine, which the pipeline locates once it resolved a product and hands the backend in the product.

No layer below `platforms/` imports a backend. Backends and engine ports register through the entry point groups `haylen.backends` and `haylen.engine_ports` of `pyproject.toml`, the ones of the repository like any other, and the registry matches them by what they describe, as the [guide to ports](../platform/ports.md) explains. The rules of the code of the package, and the tests that check them, are in the [testing guide](testing.md#the-tests-of-the-tooling).

### The shape of a backend

Every backend of `tools/haylen/platforms/<name>/` has the same shape, so a reader finds each part of any platform in the same place. The class of the backend holds only the methods of `PlatformBackend`, and each method hands its work to the module of its part. A part that a platform lacks, such as the engine port of the player, has no module.

| Module | What it holds |
| --- | --- |
| `<name>_backend.py` | `<Name>Backend`, which the entry point `<name>` of `haylen.backends` names. |
| `<name>_port.py` | `<Name>Port`, the engine port, which the entry point `<name>` of `haylen.engine_ports` names. |
| `<name>_platform.py` | `<Name>Platform`, what the backend and the engine port both declare, such as the targets, the binary interfaces, the toolchain and the graphics APIs. The backend and the port never import each other. |
| `<name>_contributions.py` | `<Name>Contributions`, the contribution types and the sections of `haylen.json` that the backend declares, with their JSON Schemas. |
| `<name>_project.py` | `<Name>Project`, which writes the generated project from the template in `template/`. |
| `<name>_verifier.py` | `<Name>Verifier`, the checks of a built app. |
| `<name>_launcher.py` | `<Name>Launcher`, which installs and runs a built app. |
| `<name>_ui_tests.py` | `<Name>UiTests`, which runs the UI tests of an app for `app test`. |
| `<name>_app_check.py` | `<Name>AppCheck`, which checks for `app check` that an app starts and ends as it should. |
| One module for each package format | Such as `desktop_installer.py` and `desktop_steam.py`, each with the `FORMAT` that `app package --format` takes. |

The other modules of a folder hold the pieces that those parts share, such as the bundle of an Apple app, the tools that only this backend runs and the readers of the files of its platform.

```python
class WebBackend(PlatformBackend):
    def verify(self, product: BuildProduct) -> VerificationReport:
        return WebVerifier(self.context).verify(product)

    def run(self, product: BuildProduct, launch: LaunchRequest) -> None:
        WebLauncher(self.context).run(product, launch)
```

## Requirements

Every machine needs uv and a C++20 compiler. The development group of `pyproject.toml` pins CMake, Ninja and clang-format, which uv installs from `uv.lock` with the tooling and puts on the path of every command that runs through the launcher `haylen`, so every machine and every job of CI builds and formats with the same versions. The command `haylen doctor` shows, for every target or for the one that `--target` names, its backend, the engine port that builds its engine, its installed SDKs and every tool that a build of the app or of its engine SDK needs with its version, and says what is missing and how to get it. It downloads nothing and accepts no license.

```sh
haylen doctor
haylen doctor --target android
```

What each target needs on top of that:

| Targets | Host | Graphics APIs | Also install |
| --- | --- | --- | --- |
| `player` | macOS, Windows, Linux | Those of the host | What the desktop SDK of the host needs, below. |
| `macos`, `catalyst`, `ios`, `ios-simulator`, `tvos`, `tvos-simulator`, `visionos`, `visionos-simulator` | macOS | Metal | Xcode 27.1 or later with its Metal toolchain (`xcodebuild -downloadComponent MetalToolchain`), and the simulator runtime of a platform to run apps on it, such as `xcodebuild -downloadPlatform tvOS`. Xcode 27.3 or later to run apps on an iPhone, an iPad, an Apple TV or an Apple Vision Pro, since the tooling finds these devices by the fields that its `devicectl` writes. |
| `windows` | Windows | Direct3D 12, Direct3D 11, Vulkan, OpenGL | Visual Studio with the C++ workload, Git for Windows, whose `patch` applies the patches of the dependencies, and a Perl for Windows with NASM, with which OpenSSL configures and assembles its build, such as Strawberry Perl, whose `perl/bin` and `c/bin` folders go on `PATH`. Run the commands from a developer command prompt, so MSVC is on `PATH`. |
| `linux` | Linux | Vulkan, OpenGL | Clang 21 or newer with its sanitizer runtimes, lld and LLVM, the [one toolchain of Linux](#the-toolchain-of-linux), GNU Make, which runs the build of OpenSSL, and GNU patch, which applies the patches of the dependencies, such as `clang lld llvm libclang-rt-dev make patch` on Debian and Ubuntu. The SDK and the apps need no more, since [the sysroot](#the-sysroot-of-linux) holds the headers and the libraries that they build against. The tests and the benchmarks of the engine build against the system of the machine, so they also need the development packages of X11, Xext, Xrandr, Xcursor, Xfixes, Xi, the screen saver and XTEST extensions, OpenGL, EGL, Wayland, xkbcommon, libdecor, D-Bus, IBus and udev, such as `libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev libgl1-mesa-dev libegl-dev libwayland-dev libxkbcommon-dev libdecor-0-dev libdbus-1-dev libibus-1.0-dev libudev-dev` on Debian and Ubuntu. The configure of SDL stops when an X11 package is missing. SDL builds its Wayland support, the window decorations of GNOME, the input methods of IBus and Fcitx and the hotplug of controllers through udev with the others. |
| `android` | any | Vulkan, OpenGL ES 3 | The Android SDK that `ANDROID_HOME` or `ANDROID_SDK_ROOT` names, with NDK `30.0.16248370`, platform 37.2 and platform-tools, and JDK 17 or newer. |
| `web` | any | WebGPU, WebGL2 | `git`, on Linux also `xz`, with which the Emscripten SDK unpacks its tools, and a browser with WebGPU or WebGL2 to run it. |

A backend builds only on the hosts it declares, so the targets of macOS, Windows and Linux build on their own system, while Android and the web build from every host. Apple builds of the engine and of apps precompile their shaders with the Metal toolchain, a component of Xcode that Xcode downloads apart, so the build of an Apple SDK or of an Apple app stops with the command that installs it when it is missing.

Blender is an optional tool that no target needs. Every build of an app whose content holds [models of other formats](../3d/models.md#models-of-other-formats) than glTF, and the commands `haylen app import` and `app export`, run Blender 4.2 or later without a window to convert them, and find it where the environment variable `HAYLEN_BLENDER` names its program, or where each system installs it: `/Applications/Blender.app` on macOS, the folders of `Blender Foundation` in Program Files on Windows and the command `blender` of the path on Linux. The group `Optional tools` of `haylen doctor` shows the one it finds.

### Tools that the tooling brings

The tooling downloads, or builds, the other tools the first time a command needs them, through the classes of `tools/haylen/toolchains` and of the backends that run them alone, such as XcodeGen in `tools/haylen/platforms/apple`, bundletool in `tools/haylen/platforms/android` and the tools of the installers in `tools/haylen/platforms/desktop`. It keeps them in `.tools/` at the root of the repository. Each tool is pinned to one version in its class, and a new pin downloads its own copy. The downloads of the shader compiler, the packages of the sysroot of Linux, Gradle, XcodeGen, bundletool, Inno Setup and the AppImage tools are also pinned by their SHA-256 hashes. A download whose hash differs is deleted and stops the command. A zip unpacks into a folder next to its own, which moves into place only once it is complete, so a command that stops while it unpacks leaves no tool that looks installed.

| Tool | Version | Folder | Used by |
| --- | --- | --- | --- |
| `haylen-shaderc` | The release that `engine/cmake/haylen-shader-compiler.json` pins | `.tools/haylen-shaderc-<commit>` | Every build of the engine and the shaders of every app, which the tooling compiles, as [the shader compiler](#the-shader-compiler) explains. |
| Emscripten SDK | 7.0.0 | `.tools/emsdk` | The web SDK, the runtimes that web apps link and the checks of the web. |
| Gradle | 9.9.1 | `.tools/gradle-9.9.1` | The Android libraries of the Android SDK and the Android projects of apps. |
| XcodeGen | 2.46.0 | `.tools/xcodegen-2.46.0` | The Xcode projects that the Apple backend generates, and the runner of the UI tests. macOS only. |
| bundletool | 1.18.3 | `.tools/bundletool-1.18.3.jar` | The format `apks` of `app package` on Android, which installs a bundle in the local testing mode of Google Play. |
| Inno Setup | 7.1.1 | `.tools/inno-setup-7.1.1` | The Windows installer of `app package --format installer`, installed in portable mode, without an uninstaller or entries in the registry. Windows only. |
| The official validator of glTF | 2.0.0-dev.3.10 | `.tools/gltf-validator-2.0.0-dev.3.10` | [The proof of glTF](testing.md#the-proof-of-gltf), which also downloads the official sample models into `.tools/gltf-samples-<commit>`. |
| The sysroot of Linux | glibc 2.28 with the C++ library of GCC 15 | `.tools/linux-sysroot-<key>-<architecture>` | Every Linux build that ships, as [the sysroot of Linux](#the-sysroot-of-linux) explains. Linux only. |
| appimagetool, the AppImage runtime and patchelf | 1.9.1, 20251108 and 0.19.3 | `.tools/appimage-1.9.1` | The AppImage of `app package --format installer`. Linux only. |

The Android SDK and NDK, Java, LLVM and Chrome are tools of the machine, which the tooling finds and never downloads: the SDK through `ANDROID_HOME` or `ANDROID_SDK_ROOT`, the pinned NDK inside it, Java through `JAVA_HOME` or `PATH`, the LLVM of fuzzing through `--llvm` or `HAYLEN_LLVM`, and the Chrome of the checks of the web through `HAYLEN_CHROME` or the browsers of the machine.

Emscripten comes from its repository through `git`. An SDK of another version fetches the newest list of releases and installs the pinned one. Every web build tree records the version of Emscripten that configured it. A tree of another version builds again from nothing, because Emscripten keeps no binary compatibility between versions.

### The shader compiler

The Haylen shader compiler, `haylen-shaderc`, compiles the shaders of the engine and of apps. It lives in its own repository, [haylen-shader-compiler](https://github.com/haylen-org/haylen-shader-compiler). The compiler keeps one version, `1.0.0`, with one release of that name, which every change of the compiler rebuilds at its one commit. The file `engine/cmake/haylen-shader-compiler.json` pins that release and the commit it was built from. It lists a prebuilt binary with its SHA-256 hash for each system and processor, and the source archive of the commit with its hash.

The script `engine/cmake/haylen-shader-compiler.cmake` provides the compiler from those pins, in the same way for the tooling and for CMake:

1. It names the machine by its system and processor, such as `macos-arm64` or `windows-x64`.
2. The release ships binaries for macOS on Apple silicon and Intel, Linux on x64 and ARM64 with glibc 2.28 or later, and Windows on x64, and on ARM64 from Windows 11. On those machines the script downloads the binary and checks its hash.
3. On any other machine, it downloads the source of the commit, checks its hash and builds the compiler with CMake on half of the processors.
4. It keeps the compiler in a folder named after the first seven characters of the commit, with the library of DXC that the compiler loads from its own folder to compile the target `dxil`, and the licenses of both. The compiler keeps one version and rebuilds its release at every change, so a new pin brings its own compiler under the same version.
5. Builds that configure at the same time wait for the first one, which moves the finished compiler into place.

The tooling runs it with `.tools/` as the folder of the compilers and hands the result to every build tree as `HAYLEN_SHADERC`. Set the environment variable `HAYLEN_SHADER_COMPILER` to a build of the compiler, and the tooling uses that one instead. A CMake project that adds the engine runs the same script when `HAYLEN_SHADERC` is empty, as the [CMake options](#cmake-options) describe.

```sh
HAYLEN_SHADER_COMPILER=~/haylen-shader-compiler/build/haylen-shaderc haylen engine build
```

The compiler keeps every stage that it compiles in the folder `haylen-shader-stages` of the CPM source cache, which every build tree of the engine shares: its SPIR-V, its translation for each shader language, its DXIL, its Metal library and the bytecode of its HLSL. It finds a stage by the code that the stage compiles from, with everything else that decides its result, such as the target, the version of the Metal toolchain and the compiler itself, and never by the time of a file. So the first build of a machine compiles every stage, the build of another tree with the same shaders compiles none, and a change of `mesh3d.glsl` compiles only the stages whose code it reaches. The folder lets go of the stages that no build used for the longest time once it holds more than its size, and it may be deleted at any time. The twelve largest packages of 3D take 6 GB in a Debug build of macOS, `mesh3d` alone 4.4 GB, so the first configure of a tree gives the folder 13 GiB when that is at most a tenth of the free disk, prints the size it chose and keeps it in `HAYLEN_SHADER_STAGES_SIZE`. A variable of the environment of that name gives the size whatever is free, as the jobs of CI do. Otherwise the shader compiler keeps its default of 5 GiB, and a build of every package compiles some of the stages again.

One shader compiler works on every core of the machine, so a build with Ninja runs two of them at once at most, in the pool `haylen-shader-compilers`, whatever `--jobs` says. The rest of the jobs compiles C++ meanwhile. Several builds at once on one machine still add up, each with its two compilers.

The shaders of apps keep their stages in a folder of their own beside it, `haylen-app-shader-stages`, with at most 2 GiB, the constant `APPS_SIZE` of `tools/haylen/cmake/shader_stages.py`, so an app never takes the disk that the engine needs. Another folder comes from `HAYLEN_SHADER_STAGES_DIR` of the [CMake options](#cmake-options), and an empty value compiles every stage in every build.

Only the programs that open the packages of 3D wait for them. The engine embeds the packages of 2D, so its library builds them with its sources, while a build of the library, of the fuzzers or of the host tools, the check of GCC and clang-tidy compile no package of 3D. The function `haylen_join_shader_files` of `engine/cmake/haylen-shaders.cmake` joins the packages that stay files into a target, `haylen-shader-files` for those of the engine and `haylen-test-shaders` for those of the tests, and `haylen_open_shader_files` makes the link of a program wait for them:

```cmake
haylen_open_shader_files(haylen-tests haylen-shader-files haylen-test-shaders)
```

| Target | Packages that it waits for |
| --- | --- |
| `haylen` and `haylen-server` | `haylen-shader-files` |
| `haylen-headless-player`, and through it `haylen-headless`, `haylen-cpp-template`, `haylen-cpp-template-3d` and the program of any project that links it | `haylen-shader-files` |
| `haylen-tests`, `haylen-lua-tests` | `haylen-shader-files` and `haylen-test-shaders` |
| `haylen-gpu-tests`, `haylen-gltf-tests` and the benchmarks | `haylen-shader-files` |
| `haylen-sdk` and `haylen-framework` | `haylen-shader-files` |

The app of [`haylen_add_app`](embedding.md#haylen_add_app) opens no package of the build tree. It carries the packages of 3D in the folder `haylen-shaders` of its `CONTENT`, which the content tool writes, so its link waits for none. A build that is no release and that names `haylen.graphics3d` in `PLUGINS` places the [full packages](embedding.md#the-shaders-of-3d) of the tree next to its content, and only that step waits for them.

A new program of the engine that opens a package of 3D as it runs calls the function too. A change of a shader compiles its package again and links no program again.

The CMake target `haylen-shader-packages` builds every shader package of a tree and nothing else, such as with `haylen engine build --cmake-target haylen-shader-packages`, and CI keeps the stages that its jobs made between its runs, as [the stages of the shaders](testing.md#the-stages-of-the-shaders) describes.

In a Debug build a stage also holds the lines of its source, so a line that a change adds compiles again the stages whose code follows it.

### The shaders of another system

The shader compiler writes the code of every shader language on every system, so a machine can compile the shaders that another system draws with. The CMake option `HAYLEN_SHADER_LANGUAGES`, or the environment variable of the same name, says which languages the packages of a tree carry. Without it, a tree compiles the languages of its own graphics APIs. This command compiles the shaders of Windows on Linux:

```sh
HAYLEN_SHADER_LANGUAGES="dxil;hlsl5;spirv;glsl430;glsl300es" haylen engine build --cmake-target haylen-shader-packages
```

A tree takes the variable at its first configure and keeps it, so give those shaders a checkout of their own. The devices of a tree find only the languages of its packages: a program that draws through a graphics API whose language is missing stops with an error.

The Metal libraries are the exception. The Metal toolchain of Xcode makes them, so they compile only in an Apple build on a Mac. A tree of another system that names a Metal language stops at its configure, unless `HAYLEN_COMPILE_METAL_LIBRARIES` is off. Its packages then carry the Metal code alone, which the Metal device compiles when the app starts.

## Engine SDKs

Apps never compile the engine. They build against an engine SDK, a prebuilt engine for some targets with a manifest that says exactly what it holds, and `haylen sdk build` compiles the engine for apps, which the app commands that build also run for an SDK they lack. It asks the engine port that builds the engine for the targets it names, finds the tools that port needs, and installs the SDK into `build/sdk/<port>-<configuration>`, such as `build/sdk/apple-release`.

```sh
haylen sdk build --target player
haylen sdk build --target ios --target ios-simulator
haylen sdk build --target android --architecture arm64-v8a
haylen sdk build --target web --config Debug
haylen sdk list
```

The option `--target` repeats, and every target it names must belong to one engine port, so the SDK of each port builds with a command of its own. The option `--config` is `Release` by default, `--architecture` limits the build to some architectures of the targets, and `--output` installs into another folder, such as one that the variable `HAYLEN_SDK_PATH` names for apps of other checkouts. The command `haylen sdk list` lists the installed SDKs with their port, configuration and slices, and whether the engine sources of this checkout built them.

### What an SDK holds

The engine port writes `haylen-sdk.json` into the folder of the SDK, whose fields the [reference of `haylen-sdk.json`](../reference/haylen-sdk-json.md) lists. Next to it, the command puts [`llms.txt`](../llms.txt), the short guide for an AI that writes apps.

A port keeps the slices of its folder that the same engine sources built in the same configuration, so building one slice later adds it to the SDK. An SDK of other sources or another configuration leaves the folder before the first new slice installs.

| Engine port | Targets | What its SDK holds |
| --- | --- | --- |
| `desktop` | `player`, `server`, `windows`, `linux` | One slice of this machine, such as `macos-arm64`, with the CMake package that `find_package(haylen)` imports, its six libraries, of which those of the engine and of the Lua layer are [several libraries on Windows](#settings-of-release-binaries), and the desktop player `haylen`, the headless player `haylen-headless`, the [dedicated server](../network/dedicated-server.md) `haylen-server`, the content tool `haylen-content` and the model tool `haylen-model` as host tools. It builds only for the machine it runs on. |
| `apple` | `macos`, `catalyst`, `ios`, `ios-simulator`, `tvos`, `tvos-simulator`, `visionos`, `visionos-simulator` | `Haylen.xcframework` with the engine and the runtime of every slice in its `libhaylen.a`, `HaylenLua.xcframework` with the Lua layer and the Lua player of every slice in its `libhaylen-lua.a`, both signed ad hoc, the headers, the CMake package of native libraries, `haylen-apple.json` with the settings of Apple projects, the privacy manifest of the engine and the Swift helpers of the bridge. |
| `android` | `android` | One slice per ABI, with the CMake package that the native code of apps links, its four libraries and the list `haylen-android.json` of the system libraries of the engine under `abis/`, and what every ABI shares: the Android libraries of the engine in the local Maven repository `maven/` and the shader packages of 3D in `shaders/`. |
| `web` | `web` | The web player, which runs any package that its page hands it, with the processor of its audio output, the worker of its content store and the page side and the worker of the [Worker mode](#hosting-the-runtime), and the Emscripten CMake package with its four libraries, which release runtimes and C++ apps link. |

The library of the engine of every SDK holds nothing of Lua, and the Lua layer is a library of its own, which only the apps that run Lua link. The SDKs of CMake packages, the desktop, Android and web SDKs, hold four libraries, and the desktop SDK two more, with the dedicated server and with the GoogleTest of the test kit, which `haylen-sdk.json` lists under the `libraries` of each slice with their files:

| Library | What it holds | Who links it |
| --- | --- | --- |
| `haylen` | The engine with its dependencies, imported as `haylen::engine`. | Every app. |
| `haylen-runtime` | The runtime with the platform services, the platform layer and the GPU devices, imported as `haylen::runtime`. | Every app. |
| `haylen-lua` | The Lua layer with the Lua runtime of Varn, imported as `haylen::lua`. | Lua apps, through the player, and C++ apps whose `cpp.lua` is `true`. |
| `haylen-player` | The object of the Lua player, which defines the application of a Lua app, imported as `haylen::player`. | Lua apps. |
| `haylen-server` | The [dedicated server](../network/dedicated-server.md) with the headless platform and its entry point, imported as `haylen::server`, only in the desktop SDK. | Server apps, instead of `haylen-runtime`. |
| `haylen-test` | GoogleTest with its main function, which `haylen::test` links next to the [fakes of the contract](contract.md#the-fakes-of-the-test-kit), only in the desktop SDK, whose headers hold the headers of GoogleTest. | The [tests of plugins](testing.md#the-tests-of-a-plugin), which `haylen plugin test` builds. |

The Apple slices list two libraries, since they merge the runtime into `haylen`, the `libhaylen.a` of `Haylen.xcframework`, and the Lua player into `haylen-lua`, the `libhaylen-lua.a` of `HaylenLua.xcframework`. The player is a member of its own in that library, and a link takes it only when nothing else defines `haylen::core::Application::create` and `configureProcess`. So a C++ app that runs Lua with an application of its own links the same framework as a Lua app.

Each target finds its slice after the requirements of its plugins are known and before its project is generated. A slice serves a target only when its system, environment, architecture, binary interface, toolchain and configuration match, the current engine sources built it, it runs on the oldest system that the app supports and it holds the graphics APIs that the app asks for. When no installed SDK of the current engine sources holds an architecture of the target in the configuration of the engine, the commands that prepare or build the app first build its SDK through the engine port, as `haylen sdk build` does. That step says why and how long a first build takes: from half an hour to a little over two hours by the machine, while a build of changed sources compiles only what changed. The commands that only read a product, `project inspect` and `app verify`, never build. They stop with the error `incompatibleSdk`, which names the `haylen sdk build` command to run. Every command stops the same way for an SDK of the current sources that serves no app of the target, such as one that runs only on newer systems than the app. The command `app build` takes the SDK of `--engine-config`, `Release` by default.

The SDK names its sources by a hash of every file of `engine/` that reaches an SDK. A command reads those files once, several at a time, and all of its steps take that one answer, also when a file changes while the command runs, which the next command sees. The read takes about a second on a machine at rest. On one that is busy, or whose virus scanner checks every file, it takes far longer, so after two seconds a step says what the command reads and how far it came.

A host tool of another system or architecture never runs. The shader packages of 3D and protected releases take the content tool of the desktop SDK of this machine, and textures, models and bakes take its model tool, whose engine port declares that its SDK carries them in the `host_tools` of its `PortDescription`. When no installed SDK of the current engine sources holds the tools, the commands that prepare or build a Release of any target first build that SDK in the configuration of the engine. They do it in a step of its own that says why, as they build the SDK of the target. The commands `app verify`, `app bake boolean`, `app bake collision`, `app bake fracture` and `app bake vertex-animation` and the commands of `haylen content` stop with the `haylen sdk build` command to run instead, such as `haylen sdk build --target player` on macOS.

The SDK of each platform carries these parts for apps.

### Haylen.xcframework

The command `haylen sdk build` with the Apple targets builds the Apple SDK into `build/sdk/apple-<config>/`. It holds two frameworks with one static library per slice. The library `libhaylen.a` of `Haylen.xcframework` merges, with `libtool`, the engine, every dependency (the scheduler and the network of Varn without Lua, Poco, OpenSSL, libuv, Box2D, miniaudio and the rest) and the runtime, next to the public headers, and holds nothing of Lua. The library `libhaylen-lua.a` of `HaylenLua.xcframework` holds the Lua layer with the Lua runtime of Varn and Lua itself, and the Lua player as a member of its own, which defines `haylen::core::Application::create` and `configureProcess` for Lua apps. Lua apps and C++ apps whose `cpp.lua` is `true` link both frameworks, and the link takes the player only when the sources of the app define no application of their own. Other C++ apps link only `Haylen.xcframework`. The SDK is built in these steps:

1. Every architecture is a CMake build of `engine/` with `HAYLEN_BUILD_SDK` and `HAYLEN_BUILD_FRAMEWORK`, in `build/engine/apple-<slice>-<arch>-<config>`.
2. The script `haylen-install.cmake` merges the engine and the runtime, as it does for the [SDK](embedding.md#find_package-and-the-sdk).
3. The script `haylen-framework.cmake` merges both into `libhaylen.a`, and the Lua layer of `haylen-install.cmake` with the player into `libhaylen-lua.a`. It writes `haylen-apple.json` with the lists of system frameworks in `haylen-app.cmake`, the same lists that `haylen_link_runtime_platform` links into CMake apps, and the preprocessor definitions that C++ sources compile with against the headers.
4. The tool `lipo` joins the architectures of a slice, and `xcodebuild -create-xcframework` joins the slices of each framework. A slice that the SDK folder holds from the same engine sources and configuration stays, so building one slice later adds it.
5. The tool `codesign` signs both frameworks ad hoc with `--sign -` and `--timestamp=none`, and `codesign --verify --strict` checks the signatures, so Xcode takes them as signed and a broken signature stops the build of the SDK.
6. The component `haylen-framework` of `cmake --install` holds the two libraries of each architecture with the headers, their digest and the CMake package of native libraries. The engine port copies `haylen-apple.json`, the privacy manifest of the engine, its Swift helpers, the headers and the CMake package that gives native libraries `haylen::native` into the SDK folder, and lists them in `haylen-sdk.json`.

| Slice | Architectures | Built with |
| --- | --- | --- |
| `macos` | arm64, x86_64 | The macOS SDK. |
| `ios` | arm64 | `CMAKE_SYSTEM_NAME=iOS` and the `iphoneos` SDK. |
| `ios-simulator` | arm64, x86_64 | `CMAKE_SYSTEM_NAME=iOS` and the `iphonesimulator` SDK. |
| `ios-maccatalyst` | arm64, x86_64 | `engine/cmake/haylen-catalyst.toolchain.cmake`, which compiles for the `macabi` flavor of iOS against the macOS SDK and its `iOSSupport` folder, because CMake has no system name for Mac Catalyst. The engine treats the build as iOS. |
| `tvos` | arm64 | `CMAKE_SYSTEM_NAME=tvOS` and the `appletvos` SDK. |
| `tvos-simulator` | arm64, x86_64 | `CMAKE_SYSTEM_NAME=tvOS` and the `appletvsimulator` SDK. |
| `xros` | arm64 | `CMAKE_SYSTEM_NAME=visionOS` and the `xros` SDK. |
| `xros-simulator` | arm64 | `CMAKE_SYSTEM_NAME=visionOS` and the `xrsimulator` SDK. The visionOS build of OpenSSL in Varn names no architecture and always comes out arm64, so the slice has no x86_64, the target `visionos-simulator` builds arm64 alone and Intel Macs run no visionOS simulator. |

The slices target the oldest systems that the code of the engine allows, which each slice records in `haylen-sdk.json` as the floor of the apps that link it:

- iOS and tvOS 16.3, and Mac Catalyst 16.4, which is macOS 13.3 on the Mac. Those releases have a C++ library whose `std::format` formats floating point numbers, which the engine uses for text and logs. The toolchain itself reaches back to iOS and tvOS 15 and macOS 12, and a build for iOS 15 fails only on `std::format` with floating point.
- visionOS 1.0, its first release, whose C++ library already formats floating point numbers with `std::format`.
- macOS 14.0, the first release with the display link of a screen on the run loop, `CADisplayLink`, which plays the frames of a macOS app, so the main thread waits in the run loop between them as the main thread of every native app does. The C++ library of macOS formats floating point numbers with `std::format` from 13.3 on, SDL runs from macOS 10.13 on, and the Metal device from macOS 10.15 on, where Metal sorts GPUs into the families that it asks about, so none of them sets the minimum.
- Mac Catalyst starts at 16.4 rather than 16.3, because Xcode maps iOS 16.3 to macOS 13.2.
- The engine parses floating point numbers with fast_float, because `std::from_chars` for floating point needs iOS, tvOS and macOS 26.

The engine port passes the versions as `CMAKE_OSX_DEPLOYMENT_TARGET`, and the Apple projects of apps take the floor of their slice as their deployment target when the app sets no newer one.

The SDL platform layer enters the main callbacks of SDL itself, so the runtime never defines `main` on Apple platforms. The app calls `haylen_main` instead, which `haylen/platform/apple/HaylenMain.h` declares and the `main.m` of the generated project calls:

```objc
#import "haylen/platform/apple/HaylenMain.h"

int main(int argc, char* argv[]) {
    return haylen_main(argc, argv);
}
```

When the system ends the app with `SIGTERM`, such as when the Simulator quits while the app runs, Xcode stops the app at `return haylen_main(argc, argv);` with "signal SIGTERM". That is the debugger, which stops on every signal before the app receives it, and not a crash. The frames of UIKit and AppKit run inside `haylen_main`, so the debugger shows that line. Continue in Xcode, and the app quits the way it quits when the system asks it to: SDL turns the signal into a request to quit, the app hears `appQuitRequested`, and the engine stops and saves what it keeps. A run without the debugger never stops there. To keep the debugger running on the signal, type `process handle SIGTERM --stop false --notify true` in the console of the debugger, or put that line in the `~/.lldbinit` file.

Native plugins register their bridge handlers through their context while the app launches, as the [plugin guide](../platform/plugins.md#the-apple-part) describes, and so does the native code of an app, which is the local plugin `app` in `plugins/app/`. Plain macOS executables of CMake projects, and the macOS desktop player, get the same `main` from `engine/src/runtime/apple/Program.cpp`.

### The system libraries of the engine

The engine links only the frameworks and the libraries of the system that every app needs to run, which `haylen_link_runtime_platform` of `engine/cmake/haylen-app.cmake` gives the runtime, CMake apps and the settings `haylen-apple.json` of the Apple SDK. A capability that only some apps use, such as the camera, notifications or the controls of what plays, brings its frameworks with the plugin that serves it. The build of every slice of the Apple SDK checks with `nm` that each framework of its list gives the merged `libhaylen.a` at least one symbol that the library leaves undefined, from the stubs of the framework in the SDK of Xcode, and fails with the frameworks that give none, so no framework stays linked once the code that used it leaves.

The Android SDK keeps the list `HAYLEN_ANDROID_LIBRARIES` of the same file. The library of every app, `haylen-app`, links them with `--as-needed`, so it records in its entries `DT_NEEDED` only the libraries whose symbols it uses. The SDK of every ABI keeps the list in `haylen-android.json`, and the verification of every Android build reads those entries through the ELF reader of the tooling and fails when a listed library is missing from them, or, for the library of a Lua app whose plugins link no engine part, which holds only the engine, when the library needs one that the list lacks. The only libraries outside the list are `libc.so`, `libm.so` and `libdl.so`, which the clang driver of the NDK adds to the link of every shared library.

| Framework or library | Platforms | Why the engine links it |
| --- | --- | --- |
| `AppKit`, `Foundation` | macOS | The application, the windows, the menus, the views and the strings of the system. |
| `Foundation`, `UIKit` | iOS, iPadOS, Mac Catalyst, tvOS, visionOS | The application, the scenes, the views and the strings of the system. |
| `Carbon` | macOS | The keyboard layouts that SDL reads. |
| `CoreFoundation`, `CoreGraphics` | macOS, and `CoreGraphics` on every Apple platform | The displays, the geometry and the collections of the system. |
| `CoreText` | Every Apple platform | The fonts of the system that text falls back on. |
| `Metal` | Every Apple platform | The GPU device of Metal. |
| `QuartzCore` | Every Apple platform | The Metal layer of the views and the display link that plays the frames. |
| `GameController` | Every Apple platform | Gamepads, the keyboards and mice of iPads and TV remotes. |
| `CoreHaptics`, `ForceFeedback` | macOS | The rumble of gamepads, through GameController and SDL. |
| `AVFoundation`, `AudioToolbox`, `CoreMedia`, `CoreVideo` | Every Apple platform | The audio session, the audio output and the decoding of videos. |
| `CoreAudio` | macOS | The audio devices of the Mac, which miniaudio links with `AudioToolbox` instead of opening them while it runs. |
| `Network` | Every Apple platform | The state of the network. |
| `IOKit` | macOS, Mac Catalyst | The battery and the devices of HID that SDL reads. |
| `UniformTypeIdentifiers` | Every Apple platform | The type of a video file that AVFoundation opens. |
| `Security` | Every Apple platform | The answer of the system whether it trusts the certificate of a server, for `wss://` addresses and WebTransport. |
| `ARKit`, `CompositorServices` | visionOS | The immersive spaces of XR: the compositor layer that their frames draw into, and world tracking, which places the head and keeps the anchors, and which asks the person for nothing. |
| `shell32`, `shcore`, `shlwapi`, `ole32`, `oleaut32`, `advapi32`, `uuid` | Windows | The shell, the DPI awareness, COM and the registry that the runtime uses. |
| `dwrite` | Windows | The fonts of the system. |
| `iphlpapi` | Windows | The addresses of the machine in its own network, which the players of one house tell each other for a direct connection. |
| `mfuuid` | Windows | The names of the formats of Media Foundation, which decodes videos. Its libraries `mfplat.dll` and `mfreadwrite.dll` load while the app runs, since the N editions of Windows leave them out. |
| `uiautomationcore` | Windows | The accessibility of the UI for screen readers. |
| `runtimeobject`, `CoreMessaging` | Windows | The display information of the Windows Runtime, which tells the changes of the brightness and the SDR white of a monitor, and the dispatcher queue of the thread of the window that its events reach. |
| `android`, `log` | Android | The native activity, the window with its transactions, the assets and the log. |
| `EGL` | Android | The context of OpenGL ES. |
| `jnigraphics` | Android | The pixels of the bitmaps of the video streams of plugins. |
| `mediandk` | Android | The decoding of videos, whose functions of Android 9 the decoder references weakly behind a check of the version, so apps run on Android 8.1 without videos. |

On Linux the runtime links no library of the desktop and opens `libgio-2.0.so.0`, `libfontconfig.so.1`, `libpulse.so.0`, `libpulse-mainloop-glib.so.0`, and for videos `libgstreamer-1.0.so.0` and `libgstapp-1.0.so.0`, while it runs, where the system has them, as the libraries that SDL and miniaudio open.

### The Android libraries

The folder `engine/platform/android` is a Gradle project with five modules. The module `haylen` is the Android library (AAR) with the namespace `dev.haylen`. It holds:

- `HaylenActivity`, a `GameActivity` of the AndroidX games libraries and so an `AppCompatActivity`. It draws the app in a `SurfaceView` of an ordinary view hierarchy and installs the splash screen. It hides the system bars, apart from the ones that the app shows, and reports the safe area, the on-screen keyboard and the orientation of the screen. It forwards low-memory warnings. It takes the back button through an `OnBackPressedCallback` while the app captures it, and hands its events to the plugins.
- `HaylenEngine`, the engine of the process, which loads the native library of the app once, for the first activity or the first hold of a plugin, with `HaylenEngineHold` for the holds and `HaylenDisplay` for the displays of plugins, and `HaylenSystemState`, which follows the displays, the theme, the languages, the battery, the power saving, the thermal status and the time zone for the whole process from that moment.
- `HaylenLinkActivity`, which hands the links and notifications of the app to the activity.
- `HaylenTextInput` with its two `HaylenEditText` views, the hidden fields that take turns to edit the focused text field of the UI.
- `HaylenAudioSession`, which holds the audio focus of a session that does not mix with other apps in the foreground and while the app plays in the background and puts the audio of the device in the mode of a call in the voice mode, `HaylenBackgroundAudio`, which reads whether the merged manifest declares a service of the type `mediaPlayback`, as the [audio guide](../audio/audio.md#playing-in-the-background) describes, `HaylenNetwork`, which follows the network while the app holds the permission `ACCESS_NETWORK_STATE`, `HaylenBattery`, `HaylenPowerSaving`, `HaylenThermalState` and `HaylenTimeZone`, which follow the battery, the battery saver, the thermal status and the time zone, and `HaylenAccessibility`, which follows the accessibility settings.
- `HaylenAccessibilityTree`, which serves the elements of the UI to TalkBack and the other accessibility services.
- `HaylenDisplays`, which follows the displays of the device, `HaylenOutputs`, which shows the outputs of the app on the other displays, and `HaylenFold`, which reports the fold of foldable and dual-screen devices through Jetpack WindowManager.
- `HaylenBridge`, the bridge of the process inside the library, which JNI calls and the contexts of plugins add their handlers to, and the host of the Android parts of [plugins](../platform/plugins.md#the-android-part): `HaylenPluginProvider`, which starts them when the process starts, and the classes `HaylenRuntime*` that implement the faces of `haylen-plugin-api`, such as `HaylenRuntimePluginContext`, `HaylenRuntimeOverlay`, `HaylenRuntimeScreen` and the streams `HaylenRuntimeVideoStream` and `HaylenRuntimeAudioStream`, with the screens of plugins in `HaylenScreens`.
- The splash themes, the R8 rules for the classes that C++ calls by name, the Kotlin HTTP transport of Varn and the Java class of its data views.

Its Java and the Java of its tests compile with every warning of `javac` on, through `-Xlint:all`, and `-Werror` fails the build on any of them, apart from the [deprecated Android calls](#deprecated-android-calls) that the SDK offers no replacement for.

#### Verified Gradle dependencies

Every Gradle project of the repository checks each artifact and each POM that Gradle downloads against the SHA-256 in its `gradle/verification-metadata.xml`: the Android libraries of `engine/platform/android`, the runner of the UI tests of `engine/tests/devices/android` and the generated project of every app, whose hashes the template of the Android backend keeps in `tools/haylen/platforms/android/template/verification-metadata.xml` with those that the Android modules of plugins add, as the [guide of plugins](../platform/plugins.md#verified-dependencies) describes. A change of a version of the Android Gradle plugin, Kotlin or a library writes the file again from what Gradle downloads into an empty Gradle home, so every hash comes from the artifact that its repository publishes:

```bash
GRADLE_USER_HOME="$(mktemp -d)" gradle -p engine/platform/android --write-verification-metadata sha256 publish -PhaylenVarnSourceDir=<varn> -PhaylenMavenDir=<maven> -PhaylenBuildDirectory=<build>
```

The tool `aapt2` comes as one artifact for each system, and Gradle writes the hash of the one of the machine alone, so the files list the artifacts of Linux, macOS and Windows, which the Maven repository of Google publishes next to each other. The template trusts the group `dev.haylen`, whose libraries come from the Android SDK of the developer at the version of the engine.

The manifest of `haylen` declares only the OpenGL ES 3 requirement, with no permission and no component. So the permissions, the back policy and the components that only some apps want never reach an app through it. The other modules stand beside it:

- `haylen-plugin-api` holds the faces of the package `dev.haylen.plugin` that plugins compile against, `HaylenPlugin`, `HaylenPluginContext` and the types they take, and the class `com.varn.VarnDataView` of the data views, with AppCompat and the activity library as APIs, and `haylen` depends on it as an API and implements it. Its Java compiles with the same warnings.
- `haylen-links` holds only a manifest, which declares the exported `HaylenLinkActivity` of `haylen` for plugins of links and notifications.
- `haylen-coroutines` holds `HaylenCoroutines` of `dev.haylen.plugin`, with `haylen-plugin-api` and `kotlinx-coroutines-android` as APIs, as the [plugin guide](../platform/plugins.md#engine-libraries) describes.
- `haylen-wear` holds `HaylenWearAmbient`, which follows the ambient mode of a watch with the `AmbientLifecycleObserver` of `androidx.wear:wear`, and its manifest names it in the meta-data `dev.haylen.ambient`, which `HaylenActivity` reads on a watch. Only the apps for watches take it, so the apps for phones carry none of the libraries of Wear OS.

The library holds no native code, since every app links the engine into its own library, `haylen-app`, through `haylen_add_app`. The native SDK of the engine covers arm64-v8a, armeabi-v7a, for the 32-bit Android TV devices still in use, and x86_64, for emulators, from Android 8.1 (API 27) on. The NDK r30 links the arm64-v8a and x86_64 libraries with 16 KB page alignment, which Android 15 devices with 16 KB pages need, and `ANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES` makes it explicit. 32-bit ARM has no 16 KB pages and keeps 4 KB alignment.

The Android library needs API 27 because miniaudio plays through AAudio from Android 8.1 on, as the [build guide](#dependencies) explains. The others need less: GameActivity needs API 21, AppCompat and the activity library need API 23, and the HTTP transport of Varn needs API 24. `HaylenActivity` reaches the system bars through `WindowCompat` and `WindowInsetsControllerCompat` of `androidx.core`, and covers display cutouts from Android 9 on, where cutouts exist. Back reaches `HaylenActivity` only through the `OnBackPressedCallback` that it enables while the app takes back or edits a text field. Android 13 and later call it through the back callbacks of the window, which the generated manifest turns on with `android:enableOnBackInvokedCallback`. So the system plays its predictive back animation when back leaves the app.

The command `haylen sdk build --target android` builds the Android SDK into `build/sdk/android-<config>/` with the engine port of Android, in these steps:

1. It builds the SDK of the engine for every ABI, or for the ones that `--architecture` names, in `build/engine/android-<abi>-<config>`, one ABI after the other with the jobs of `--jobs`. So the compilers stay within those jobs, and the configures never write into the shared CPM sources at the same time.
2. It installs the CMake package of each ABI into `abis/<abi>/` of the SDK, which the native code of apps links against, with the list `haylen-android.json` of the system libraries that the engine links. The ABIs that the SDK folder holds from the same engine sources and configuration stay, so building one ABI later adds it to the SDK. The shader packages of 3D are the same for every ABI, so only the first ABI builds them, into `shaders/` of the SDK, and the trees of the others turn `HAYLEN_SDK_SHADERS` off.
3. It runs Gradle with `-PhaylenVarnSourceDir` for the folder where CPM placed Varn, `-PhaylenMavenDir` for the Maven repository and `-PhaylenBuildDirectory` for the build outputs, which go to `build/engine/android-libraries-<config>`. The task `copyVarnTransport` copies `VarnHttp.kt` of Varn into the module `haylen`, and the module `haylen-plugin-api` compiles `VarnDataView.java` from the folder of Varn, because the engine links Varn into the library of every app and only the Kotlin HTTP transport and the data views of the Android library of Varn run in the app.
4. It runs the task `publishReleasePublicationToArtifactsRepository` of every module. That publishes `dev.haylen:haylen-plugin-api`, `dev.haylen:haylen`, `dev.haylen:haylen-links`, `dev.haylen:haylen-coroutines` and `dev.haylen:haylen-wear` at the engine version, with their POMs, to `maven/` of the SDK.
5. It writes `haylen-sdk.json` with one slice per ABI, which names the CMake package and the list of the system libraries of the ABI, and the Maven repository and the folder of the shader packages of 3D that every slice shares.

Several machines can build the ABIs side by side. One of them builds its ABI with the shared parts, and each of the others adds `--slices-only`, which leaves out steps 3 and 4 and the shader packages of 3D. The command [`haylen sdk join`](../reference/commands.md#sdk-join) then makes one SDK of them, with the same files as an SDK that one machine built whole:

```sh
haylen sdk build --target android --architecture arm64-v8a --output build/slices/arm64-v8a
haylen sdk build --target android --architecture armeabi-v7a --slices-only --output build/slices/armeabi-v7a
haylen sdk build --target android --architecture x86_64 --slices-only --output build/slices/x86_64
haylen sdk join build/slices/arm64-v8a build/slices/armeabi-v7a build/slices/x86_64
```

The POM of `haylen` lists the dependencies of the library, which Gradle brings into every app:

- The Kotlin standard library.
- `androidx.games:games-activity` 4.4.2, which the Gradle module metadata pins strictly. The Java classes of GameActivity must match its native side in the library of every app, which links the same version that `engine/cmake/haylen-dependencies.cmake` pins. A change of version updates the pin, the library and the template together.
- `androidx.appcompat:appcompat` 1.8.0, `androidx.activity:activity` 1.13.0 and `androidx.core:core` 1.19.1, as APIs, which `HaylenActivity` and its plugins build on.
- `androidx.core:core-splashscreen`, `androidx.customview:customview`, whose `ExploreByTouchHelper` serves the elements of the UI to accessibility services, and `androidx.window:window-java`, the Jetpack WindowManager that reports the fold of foldable devices.

The POMs of the other libraries list `haylen`. The POM of `haylen-coroutines` also lists `kotlinx-coroutines-android`, which apps and plugins with suspending handlers get as an API, and the POM of `haylen-wear` lists `androidx.wear:wear`.

### Web and desktop

The web SDK holds the `haylen` web player, which carries the devices of WebGPU and WebGL2 and draws through WebGPU, or through WebGL2 where WebGPU does not start. It sits next to `haylen-audio-worklet.js`, the AudioWorklet processor that the runtime loads from the folder of its script, `haylen-content-store.js`, the worker of its content store, `haylen-page.js` and `haylen-worker.js`, the page side and the worker of the Worker mode, and `haylen-splash.css` and `haylen-splash.js`, the splash of every page, which every site of the web backend carries too, so a page whose address holds `hosting=worker` runs the app in a dedicated worker. The default shell of `haylen_add_app` sits next to them as `haylen.html` with the engine logo, so the player also plays the zipped package that the address of that page names, as `haylen.html?package=app.zip`. The Emscripten CMake package of the SDK links the runtime of a release and of a C++ app. The player embeds no app. In development the page hands it the package at runtime, so the same `haylen.wasm` runs every app.

The desktop SDK of this machine holds six things, which one build tree of the engine builds:

- The `haylen` player of this machine, which runs any package that its command line names, as the [build guide](#the-desktop-player) describes, and which the `player` target uses.
- The headless player `haylen-headless`, which runs an app without a window, a GPU or an audio device, such as in an automatic test.
- The dedicated server `haylen-server`, which plays the server side of an app, as the [guide of the dedicated server](../network/dedicated-server.md) describes.
- The content tool `haylen-content`, which builds the protected releases of apps, as the [content guide](../content/content.md#the-content-tool) describes.
- The model tool `haylen-model`, which prepares the [models](../3d/models.md#preparing-a-model) and the [textures](../graphics/rendering.md#encoding-textures) of apps and draws their [icons](distribution.md#the-icon-of-the-app).
- The CMake package of the engine, which the Windows and Linux projects of apps and the native libraries of the desktop link.

### The size of 3D physics

Jolt Physics, the backend of 3D physics, joins the static library of every SDK. These are the sizes of its archive in Release, with the options of the engine and without debug information, before the link of an app drops the code that the app never reaches. An app keeps only the part of it that its 3D worlds reach. Each archive compiles in about 15 seconds on 8 threads of a desktop processor.

| SDK | Architecture | Archive of Jolt |
| --- | --- | --- |
| Apple | macOS arm64 | 2.7 MB |
| Android | arm64-v8a | 4.2 MB |
| Android | armeabi-v7a | 4.4 MB |
| Android | x86_64 | 4.3 MB |
| Web | wasm32 with SIMD | 3.3 MB |
| Desktop | Linux x64 | 4.8 MB |

### The size of 3D navigation

Recast and Detour, which bake and walk the navigation meshes of `haylen.navigation3d`, join the static library of every SDK as `haylen-recast`. These are the bytes of code and data of its four libraries compiled with `-O2`, function sections and without debug information, before the link of an app drops the code that the app never reaches. Recast bakes, Detour holds the mesh and answers its queries, and the parts of crowds and of the tile cache move agents and carve obstacles. The built-in backend `recast` of the plugin `haylen.navigation3d.recast` reaches every part, so an app that keeps the plugin keeps all of them, and an app that removes it in `engine.remove` for a backend of its own links none.

| Architecture | Recast | Detour | Crowds | Tile cache | In all |
| --- | --- | --- | --- | --- | --- |
| x86-64 | 143 KB | 66 KB | 36 KB | 34 KB | 279 KB |
| arm64 | 121 KB | 55 KB | 27 KB | 29 KB | 232 KB |

### The size of the encoder of Draco

The optional built-in plugin `haylen.gltf.draco` brings the encoder of Draco, which the export of 3D models needs to compress a file with `compress = 'draco'`. An app carries it only when its `engine.add` names the plugin. These are the bytes of code and data that the encoder adds to a program that already holds the decoder of `haylen.gltf`, compiled for macOS with `-O2` and linked without the code that nothing reaches.

| Architecture | Encoder |
| --- | --- |
| x86-64 | 250 KB |
| arm64 | 248 KB |

### The size of the booleans of meshes

The optional built-in plugin `haylen.procedural3d.manifold` brings Manifold, which joins, cuts and intersects meshes for `procedural3d.combine`. An app carries it only when its `engine.add` names the plugin. These are the bytes of code and data that the library adds to a program, compiled with `-O2` and linked without the code that nothing reaches, on macOS and in a module of the web.

| Architecture | Manifold |
| --- | --- |
| x86-64 | 439 KB |
| arm64 | 284 KB |
| wasm32 | 308 KB, 105 KB with gzip |

## Build trees

The tooling keeps every build tree of the engine under `build/engine/`, apart from the trees of apps:

| Tree | What builds there |
| --- | --- |
| `build/engine/<host>-<config>` | The engine of this machine with its tests, benchmarks, tools and players, such as `build/engine/macos-debug`, which [engine configure](#engine-configure) and `haylen engine test` use. A tree with sanitizers, the Xcode generator or GCC gets its own, such as `macos-debug-thread`, `macos-debug-xcode` or the `linux-debug-gcc` of [the check of GCC](testing.md#the-check-of-gcc). |
| `build/engine/<host>-port-<config>` | The engine with the test port, which `haylen engine test --engine-port` builds, with a tree of its own for each sanitizer, such as `<host>-port-<config>-thread`. |
| `build/engine/coverage`, `build/engine/fuzz` | The trees of coverage and fuzzing. |
| `build/engine/web-gpu-tests-<config>`, `build/engine/android-gpu-tests-<abi>-<config>`, `build/engine/<platform>-gpu-tests-<config>` | The GPU tests of the web, of Android and of the Apple platforms. |
| `build/engine/<platform>-ui-tests`, `build/engine/android-ui-tests` | The runner of the UI tests on an Apple simulator or device, and the test APK of the UI tests on Android. |
| `build/engine/consumers/<mode>-<config>` | The consumer project of [engine consumers](#engine-consumers). |
| `build/engine/desktop-<config>`, `build/engine/web-<config>`, `build/engine/apple-<slice>-<architecture>-<config>`, `build/engine/android-<abi>-<config>` | The trees of the engine ports, which `haylen sdk build` reuses. The Apple port joins the architectures of a slice in `build/engine/apple-<slice>-<config>`, and the Android port builds its Android libraries with Gradle in `build/engine/android-libraries-<config>`. |

Every app of [`haylen_add_app`](embedding.md#haylen_add_app) and the page of the web player land in `bin/<target>/` inside a tree, and the other executables, such as the desktop player, the tests, the headless player, the content tool and the benchmarks, land in `bin/`. A tree configures again when CMake never configured it, its last configure failed, or another pin of the shader compiler or another uv configured it, so its shaders and its tests never use an old tool. CMake cannot change the generator of a tree, which is why the Xcode generator gets a tree of its own.

### The toolchain of a tree

Every CMake tree of the tooling, the trees of the engine, of the SDKs, of apps and of native libraries, records the toolchain that configured it in `haylen-toolchain.json`. The record holds the first line that each compiler of the tree prints for `--version`, such as `Ubuntu clang version 21.1.8`. The compilers of a Mac, such as `/usr/bin/c++`, run the compilers of whichever Xcode the developer folder names, so the record of a tree that Apple clang compiles also holds the version and the build of that Xcode, from `xcodebuild -version`, and the developer folder, from `xcode-select --print-path`, which `DEVELOPER_DIR` changes. MSVC prints its version only while it compiles, and the folder of its `cl.exe` names the version of its tools, so its record is that version.

The Microsoft compiler writes its messages in the language of its installation, among them the line that `/showIncludes` prints for every header of an object, whose prefix the configure of a tree detects and Ninja reads the dependencies of each object from. A compiler in a language with accents, such as Portuguese, writes that line in a code page that the prefix never matches, so Ninja would keep no header of any object and an incremental build would link old objects after a header changed. So every tool of a tree runs with the variable `VSLANG` of the environment at `1033`, which Microsoft documents as the language of the messages of its tools, and the compiler writes English whatever the language of its installation. The record of MSVC says so, so a tree configured with the compiler in another language configures again from nothing.

Before a command builds in a tree, it compares the record with what the compilers of the tree report now. A tree whose compilers or Xcode changed, whose compiler is gone or that keeps no record starts again from nothing, and the command prints a sentence that says why:

```text
The toolchain of the build tree `build/engine/macos-debug` changed since it was configured: Xcode 27.0 (27A5218g) in `/Applications/Xcode.app/Contents/Developer` became Xcode 27.2 (27B52) in `/Applications/Xcode-27.2.app/Contents/Developer`, so it configures again from nothing.
```

So the objects of one tree always come from one toolchain. Objects of two versions of Xcode disagree on the C++ library and the headers of the SDK, and a program linked from both can crash. The same holds for an update of the compilers of Linux in place, which keeps their path.

The other folders of `build/` belong to apps, SDKs and logs:

| Folder | What it holds |
| --- | --- |
| `build/sdk/<port>-<config>/` | The SDKs that [engine SDKs](#engine-sdks) describe. |
| `build/apps/<app>-<hash>/` | Everything that the tooling builds for an app: one folder per product, such as `ios-simulator-debug`, with its generated project, its build trees, its products and its staged package, as the [distribution guide](distribution.md) explains, and `haylen-shaders.json`, the record of the shader packages that the tooling compiled for the app, as the [shader guide](../graphics/shaders.md#compiling) explains. The folder `imported/` holds those shader packages, the GLB files of the [models of other formats](../3d/models.md#models-of-other-formats), with their record `imported.json`, and the index of the ids of the assets, and `prepared/<platform>/` the textures and models that the tooling prepared for each platform, with their record `prepared/<platform>.json`, as [encoding textures](../graphics/rendering.md#encoding-textures) and [preparing a model](../3d/models.md#preparing-a-model) explain. |
| `build/plugin-archives/` | The plugins that apps take from zip archives, unpacked into a folder for each SHA-256 that `haylen.lock` pins. |
| `build/plugin-repositories/` | The checkouts of the plugins that apps take from git repositories, at the commits that `haylen.lock` pins. |
| `build/tests/` | The copy of the app of the memory check of the web. |
| `build/logs/` | The log of each command. |

## Engine commands

The group `engine` builds the engine of this machine for developing it. Apps never build against these trees. The commands `engine fuzz`, `engine coverage`, `engine format` and `engine tidy` are in the [testing guide](testing.md), and every option of every command is in the [command reference](../reference/commands.md).

### engine configure

```sh
haylen engine configure
haylen engine configure --config Release --sanitizer address
haylen engine configure --xcode
```

Configures the tree of this machine, with `--config` (`Debug`, `Release` or `RelWithDebInfo`, `Debug` by default), `--sanitizer` (`address` or `thread`) and `--xcode`, which uses the Xcode generator on macOS for debugging the engine in Xcode. Every tree receives `HAYLEN_SHADERC`, `CMAKE_BUILD_TYPE` and `HAYLEN_SANITIZERS`, and a macOS tree targets macOS 14.0 through `CMAKE_OSX_DEPLOYMENT_TARGET`.

Every build carries the GPU device of each graphics API of its platform, which `HAYLEN_GRAPHICS_APIS` lists, and the app chooses one when it runs, as the [RHI guide](../graphics/rhi.md#choosing-the-graphics-api) describes.

### engine commits

```sh
haylen engine commits origin/main..HEAD
haylen engine commits --install-hook
```

Checks that the commit messages of a range follow the rule of the repository, one short lowercase sentence after a type prefix with no body and no trailer, such as the commits of a branch before it lands. The `checks` job of the [code checks](testing.md#continuous-integration) runs it on the commits that every push to `main` and every pull request brings. The option `--install-hook` installs the hook `commit-msg` into the checkout once, on request, so git checks each new message before it records the commit. Every worktree of the checkout shares the hook, so install it once every branch of the checkout has the command. A different hook of that name stays as it is, with a warning. Every option is in the [command reference](../reference/commands.md#engine-commits).

### engine build

```sh
haylen engine build
haylen engine build --cmake-target haylen-headless --cmake-target haylen-native-test
haylen engine build --config Release --cmake-target haylen
haylen engine build --compiler gcc
```

Configures the tree when it needs it and runs `cmake --build`. It takes the options of `engine configure`, and `--cmake-target`, which repeats, builds some CMake targets alone. Without it, it builds everything the tree defines: the engine, the `haylen` player, the headless player, the dedicated server, the content tool, the model tool, the tests and the benchmarks. Useful targets are `haylen`, `haylen-headless`, `haylen-tests`, `haylen-gpu-tests`, `haylen-native-test` and `haylen-sprites2d-benchmark`. With `--compiler gcc` on Linux, it compiles every source of every target with GCC and warnings as errors in a tree of its own instead, which [the check of GCC](testing.md#the-check-of-gcc) describes.

### engine bench

```sh
haylen engine bench
haylen engine bench --suite physics2d
haylen engine bench --suite physics2d -- --bodies 2500 --threads 1,4 --parallel-bodies 500
haylen engine bench --suite lua --jobs 4
haylen engine bench --suite render2d --graphics-api vulkan
haylen engine bench --suite render2d --gpu
haylen engine bench --suite nodes2d --target android --gpu
haylen engine bench --suite core --target ios-simulator
haylen engine bench --suite render2d --target ios --device <udid>
haylen engine bench --suite render3d --target tvos --graphics-api metal --device <udid>
haylen engine bench --suite physics2d --target android --device-farm "Google Pixel 9" --device-farm "Samsung Galaxy S25"
haylen engine bench --suite lua --target ios --device-farm "Apple iPhone 16"
```

Builds a benchmark in the Release configuration and runs it, on this machine by default. The option `--suite` picks it, `sprites2d` by default, and `--jobs` sets the jobs of the build. Every benchmark is a target of the engine, which `HAYLEN_BUILD_BENCHMARKS` adds. The guide of each subject shows the recorded results.

The benchmarks that draw, `sprites2d`, `render2d`, `render3d`, `ui`, `particles2d`, `nodes2d`, `animation2d` and `physics2d`, take `--graphics-api` with a name of `core::EnumNames<gpu::Api>` to draw through the device of that API, and `--gpu` to run once on every API that the build compiled, skipping the ones that cannot start on the machine. The [benchmarks guide](benchmarks.md) explains how they draw on a GPU and what their numbers mean.

The option `--target` runs the benchmark on a phone or an Apple TV instead, in a tree of its own: `android` on the device of `--device`, the only one connected or an emulator that it starts, `ios-simulator` and `tvos-simulator` in the simulator of `--device` or a booted one, and `ios` and `tvos` on the device of `--device`, signed for the team of `HAYLEN_APPLE_TEAM`. The option `--device-farm` runs it on the Android phones, iPhones and iPads of AWS Device Farm that its list names, with `--target android` or `ios`. The `sprites2d` and `content` suites run only on a desktop. Every place prints the same report, the rows of each run and the result of each graphics API, which the [benchmarks guide](benchmarks.md#phones-and-the-apple-tv) describes.

| Suite | Target | What it measures | Results |
| --- | --- | --- | --- |
| `sprites2d` | `haylen-sprites2d-benchmark` | Sprites drawn on the GPU of this machine, in phases. | [Rendering guide](../2d/graphics.md#sprite-benchmark) |
| `core` | `haylen-core-benchmark` | On the headless platform, the average time of: a frame of an app at rest and with a Lua scene, events and signals with C++ and Lua listeners, owners that end what they hold, timers that wait and timers that fire every frame, tweens of native values and of Lua tables with and without an owner, jobs that go to a worker and back, `parallelFor`, and JSON assets loaded in the background and on the frame thread. | [Architecture guide](../core/architecture.md#what-the-base-costs) |
| `algorithms` | `haylen-algorithm-benchmark` | The average time of: A\*, weighted A\*, jump point search, flow fields and hierarchical path finding on a 512 by 512 grid, the build of a 2D navigation mesh in tiles with 400 obstacles, its funnel paths, 2D crowd steps of 2000 agents on one thread and on the job system and the tile rebuilds of an obstacle that moves, ORCA avoidance steps on one thread, on the job system and on the job system while navigation mesh builds keep every worker busy, with the slowest of those steps, AABB and k-d tree queries, batches of physics ray casts on one thread and on the job system, and the batches of matrices, points and frustum culling of `haylen.math` next to the same work done one value at a time, with the vector instructions they ran on. | The output |
| `navigation3d` | `haylen-navigation3d-benchmark` | The average time of: the bake of a 3D navigation mesh with 300 boxes, its funnel paths, crowd steps of 2000 agents on one thread and on the job system, the tile rebuilds of an obstacle that moves, and the bake of a volume for flying agents on one thread and on the job system with its paths. | [3D navigation guide](../3d/navigation.md#costs) |
| `procedural` | `haylen-procedural-benchmark` | The average time of: wave function collapse, Poisson disk sampling with a fixed and a varying distance, random scattering, marching squares, the Delaunay triangulation of 100 thousand points and carving destructible terrain. | The output |
| `physics2d` | `haylen-physics2d-benchmark` | On the headless platform, the average time of: the step of a pile of falling boxes on one, two, four and eight threads, a settled pile with sleeping on and off, a pyramid on one and four threads and with two, four and eight sub-steps, a chain of 300 links, ragdolls that tumble down stairs, fluids of three sizes with the fluid pass alone and the whole step, ray casts and circle queries in a pile, reading the transforms of 5000 bodies with and without interpolation, the debug drawing of a pile, and a pile stepped from Lua with and without its contact and hit callbacks. | [Physics guide](../2d/physics.md#the-physics-benchmark) |
| `physics3d` | `haylen-physics3d-benchmark` | On the headless platform, the average time of: the step of piles of 4000 and 10 thousand falling boxes on one and four threads and with room for many contacts, a chain of 100 links, 100 ragdolls and 100 cars, reading the transforms of 5000 bodies with and without interpolation, rays, sphere queries, moving shapes and batches of rays in a pile, a thousand guards with senses, contact events and a wind field, and the hand-over of 4000 bodies to meshes from Lua. | [Benchmarks guide](benchmarks.md#the-benchmarks-of-3d) |
| `ui` | `haylen-ui-benchmark` | On the headless platform, a settings screen: the time to its first complete frame, and the time of a frame while it scrolls and at rest. Then collections of a hundred thousand items, flung in a list, in a grid and in a list whose rows show native views: the CPU time of a frame with the items bound, the binder calls and the cells created while flinging and at rest. Then a table and a tree of twenty and of ten thousand rows: the time of a frame while they fling and at rest. Then an editor of a hundred thousand lines: the time to open it, and the time of a frame while its lines fling and while a character types in every frame. Then a code editor of fifty thousand lines, open and with every block folded: the time of a frame while it flings and at rest. Then a screen of fifty nodes and one of five thousand whose small node gets another child: the time of the call, of the frame after it and of a frame at rest. It ends with the heap bytes of a plain node and of a resolved style. | [UI guide](../ui/ui.md#what-a-long-list-costs) |
| `render2d` | `haylen-render2d-benchmark` | On the headless platform, whole frames of sprites, shapes, text, rich text and interface components and the algorithms over buffers of a million numbers, with the draw calls, instances, uploads and allocations of each frame. | [Rendering guide](../2d/graphics.md#render-benchmark) |
| `render3d` | `haylen-render3d-benchmark` | On the headless platform, whole frames of 3D views with the same columns: lit boxes with shadows, samples, stereo, occlusion, outlines and 256 and 1000 lamps, 1 million still triangles, small triangles under a thousand lamps, dense meshes of a million triangles, 100 thousand instances with culling, ten thousand meshes with buffers of their own, in one pool and joined, 500 materials, glass and layers over the screen, a body cut open without and with its cap, 100 spots with shadows, water, ten thousand rocks of a hundred kinds with their culling by the camera, behind a ridge and by draw distance, with a bias of their levels of detail and in groups, ten thousand people of a vertex animation, 100 thousand boxes in two batches that stay and that all move each frame, 500 characters of 64 joints bent on the CPU and on the GPU, gaussian splats, the 4000 bodies of a physics world, and on a GPU a million particles, two liquids and two cloths that its compute programs move, and the rays of path tracing. | [Benchmarks guide](benchmarks.md#the-benchmarks-of-3d) |
| `particles2d` | `haylen-particles2d-benchmark` | On the headless platform, the average time of: one emitter of 100 thousand particles on one thread and on the job system, a thousand emitters of a hundred particles, spawning 200 thousand particles per second, the draw calls of both kinds of emitter, and 500 emitters updated from Lua. | [Particles guide](../2d/particles.md#the-particle-benchmark) |
| `particles3d` | `haylen-particles3d-benchmark` | On the headless platform, the average time of: one 3D emitter of about 50 thousand particles updated on one thread and on the job system and sorted into the copies that its world draws, 500 small emitters updated, and the updates of a liquid by each method and of two cloths on the job system. | [Benchmarks guide](benchmarks.md#the-benchmarks-of-3d) |
| `content` | `haylen-content-benchmark` | An app of 64 MiB of data that does not compress, 16 MiB of text, 2000 small files, a Lua module of 2 MiB, a JSON map and a picture, written to the temporary folder of the system. It times building the protected release, opening it, reading the large files in order and on four threads, reading the data in order from the app folder too, 2000 random reads of 4 KiB, and finding every small file in the catalog. It times compressing, decompressing, encrypting and decrypting chunks alone. It loads the module from its text in the app folder and as bytecode from the release, and the map, the picture and its raw pixels from the folder and from the release, so the pairs show what protection adds. It also loads the map cooked as CBOR, builds an update of two changed files with the bytes it stores and reuses, plans the download ranges of 100 thousand records, adds 256 records to a local store, and builds, opens and reads a release of 20 thousand files. Each line shows the throughput or the time, with the largest single allocation, so a reader that starts to hold whole files shows. | [Content guide](../content/content.md#performance) |
| `models3d` | `haylen-models3d-benchmark` | A skinned grid of a million vertices and two million triangles in a GLB file in memory, read through each step of the glTF reader: opening it, loading its buffers, the pass of the rules of its data on its own and reading its positions. Then its load as an asset, cold, warm and in the background with the frames that go on meanwhile, and the load of a texture of 2048 by 2048 pixels whole and streamed, with the time until its largest level shows. Then making a mesh of about a hundred thousand vertices with hard edges, with the normals of its [contours](../3d/materials.md#contours) and without. Then the mesh tools on a sphere of about a quarter of a million triangles: welding, simplifying, the levels of detail, the order for the GPU, the meshlets and sampling points, and the subdivision, the convex hull, the unwrap, the dilation and the stitch of a lightmap and the quantization of vertices. | [glTF guide](../3d/gltf.md#performance) |
| `nodes2d` | `haylen-nodes2d-benchmark` | On the headless platform, the update of a tree of 100 thousand sprite nodes after every root moved and after one root in a hundred moved, on one thread and on the job system, and its draw with every node in view and with most of them culled. | [`haylen.nodes2d`](../2d/nodes.md#performance) |
| `nodes3d` | `haylen-nodes3d-benchmark` | On the headless platform, the update of a tree of 100 thousand 3D nodes after every root moved and after one root in a hundred moved, on one thread and on the job system, the shift of the origin of a large world, and a world of 65,536 cells around a viewer at rest and one that flies. | [3D nodes guide](../3d/nodes.md), [world cells guide](../3d/world-cells.md) |
| `animation2d` | `haylen-animation2d-benchmark` | On the headless platform, an animated batch of 100 thousand sprites on one thread and on the job system, and a crowd of 2000 units animated from Lua with an animator each and with one animated batch. | [`haylen.animation2d`](../2d/animation.md#performance) |
| `animation3d` | `haylen-animation3d-benchmark` | The average time of: sampling a clip of 64 bones into one buffer, posing 64 bones with their palette, a crowd of 500 characters of 64 joints on one thread and on the job system, and skinning 10 thousand vertices of 4 influences with matrices and with dual quaternions. | [3D animation guide](../3d/animation.md#performance) |
| `terrain3d` | `haylen-terrain3d-benchmark` | The average time of, on a terrain of 1025 samples on a side: picking its chunks for a viewer that flies over it, building the mesh of a chunk of 32 cells, a brush that raises the ground, 100 thousand heights and normals, 10 thousand rays and scattering instances every 2 meters by a density map. | The output |
| `text` | `haylen-text-benchmark` | The average time of, on a Lua file of 100 thousand lines: loading it as a document, typing a character in its middle with the undo history, finding lines and the lines of offsets, highlighting it whole and again after an edit, finding every whole word, and finding and splicing the lines of a view by their heights. | [Text guide](../graphics/text.md#performance) |
| `net` | `haylen-net-benchmark` | The average time and the allocations of: the step of a server with 64 clients on the local network, the step of 8 members that send their input to each other, 10 thousand messages of one step between two peers, and on the headless platform the time that Lua takes to decode 100 states of a match of 64 players with `string.unpack`, with a byte reader and from MessagePack. | [Network architecture guide](../network/architecture.md#performance-goals) |
| `lua` | `haylen-lua-benchmark` | Runs the Lua sprite benchmark of `engine/lua/bench/script-benchmark` on the headless platform. It prints how long Lua takes to update and draw 10 thousand, 100 thousand and a million sprites kept in tables, drawn in one batch or with a call each, in a float buffer and in a sprite batch, and then how long a step of a pile of 4000 boxes takes with its hits heard through the `hit` event of the world and read with `world:readHits`. The last rows move 100 thousand 3D nodes and run 10 thousand components of Lua, through a hook of each component and through one function for the type. | [Lua guide](../core/lua.md#performance) |

### engine tools

```sh
haylen engine tools
haylen engine tools --emscripten
```

Installs the pinned shader compiler into `.tools`, or builds it where its release has no binary for the machine, and with `--emscripten` the pinned Emscripten too. The command prints where each tool lives. Every other command fetches what it needs by itself, so use `engine tools` to prepare a machine or the cache of a CI job.

### engine consumers

```sh
haylen engine consumers
haylen engine consumers --mode subdirectory --mode cpm
haylen engine consumers --mode package --sdk build/sdk/desktop-release
```

Builds `engine/tests/consumer`, a CMake project of its own with a small C++ app and a small Lua app, which adds the engine the way another repository does, as [checking the three ways](embedding.md#checking-the-three-ways) explains.

### engine deliverables

```sh
haylen engine deliverables
```

Builds everything that ships or serves as an example and that the tests of the engine never compile, in one command, and lists every part with its result and its time. [Before a landing](testing.md#before-a-landing) says when to run it, and [the reference](../reference/commands.md#engine-deliverables) names the parts.

### engine clean

```sh
haylen engine clean
```

Removes the whole `build/` folder: every build tree of the engine, every SDK, the build folders of apps and the logs. It keeps `.tools/` and the dependency cache in `.cache/cpm`. A file that stays, such as one that a running app or an editor holds open on Windows, stops the command with its path. Every other command that makes a folder again, such as a staging folder, a generated project or an installed copy, stops the same way, so no step builds on what the folder held before.

## CMake options

The tooling sets these cache variables for you. A project that adds the engine itself sets them directly.

| Option | Default | Meaning |
| --- | --- | --- |
| `HAYLEN_SHADERC` | empty | The path of a build of `haylen-shaderc`, which compiles the shaders of the engine. Empty, the configure provides the pinned compiler as [the shader compiler](#the-shader-compiler) explains, and configures again when the pins change. |
| `HAYLEN_SHADERC_CACHE` | the CPM source cache, or `tools` of the build tree without one | The folder that keeps the compilers that the configure provides, so build trees share them. |
| `HAYLEN_SHADER_STAGES_DIR` | `haylen-shader-stages` of the folder of the compilers | The folder where the shader compiler keeps the stages that it compiled, as [the shader compiler](#the-shader-compiler) explains. Empty, every build compiles every stage. |
| `HAYLEN_SHADER_STAGES_SIZE` | empty | The size in GiB that the folder of the stages keeps at most. Empty, the shader compiler keeps its default of 5 GiB. Every tree that shares the folder takes the same size, since the smallest one decides what stays. |
| `HAYLEN_SHADER_LANGUAGES` | empty, or what the environment variable `HAYLEN_SHADER_LANGUAGES` names | The shader languages whose code the shader packages of the tree carry, as a CMake list of the targets of the shader compiler: `msl-macos`, `msl-ios`, `msl-ios-simulator`, `dxil`, `hlsl5`, `spirv`, `glsl430`, `glsl300es`, `glsl310es` and `wgsl`, and those that a port names. Empty, the packages carry the languages of the graphics APIs of `HAYLEN_GRAPHICS_APIS`. The shader compiler writes every language on every system, so a machine can compile the shaders of another one, as [the shaders of another system](#the-shaders-of-another-system) shows. |
| `HAYLEN_COMPILE_METAL_LIBRARIES` | on | Compiles the Metal libraries of the shader packages of an Apple build, which need Xcode. A tree of another system whose packages carry Metal code turns it off, or its configure stops. Turn it off in a tree where you edit the shaders of the engine: a change of a shader then compiles in a fraction of the time, and the Metal device compiles the Metal code of the packages when the app starts. The GPU test of those libraries needs it on. |
| `HAYLEN_SHADER_SOURCE_MAPS` | off | Gives the shader packages of the engine in a Debug build the files and lines of their Haylen source. Turn it on to step through the shaders of the engine in a frame capture, as [captures of the shaders of the engine](#captures-of-the-shaders-of-the-engine) explains. |
| `HAYLEN_GRAPHICS_APIS` | every API of the platform | The graphics APIs whose GPU devices the static library `haylen-gpu` compiles, as a CMake list of the names of `core::EnumNames<gpu::Api>`. The default is `metal` on Apple platforms, `direct3D12;direct3D11;vulkan;openGl` on Windows, `vulkan;openGl` on Linux, `vulkan;openGlEs` on Android and `webGpu;webGl2` on the web, and a name of another platform is an error. The engine includes the `device.cmake` of the folder of each device under `engine/src/gpu`, and a name whose folder holds no `device.cmake` stops the configuration. The class `gpu::Devices` makes the devices in the default order of the platforms, whatever the order of the list, and the shaders of the engine carry the shader languages of the APIs of the list. |
| `HAYLEN_PORT_DIR` | empty | The folder of a [port](../platform/ports.md) of the engine to a platform that the repository does not hold, outside the repository. Its `port.cmake` describes the platform, the runtime that replaces the platform layer and the services, and the GPU device of the API `port` with its shader tool. The engine then builds for the platform of the port, and `HAYLEN_GRAPHICS_APIS` defaults to `port` and the APIs of the engine that the port names. |
| `HAYLEN_BUILD_PLAYER` | on when the engine is the top-level project | Builds the `haylen` player, the executable on desktop, on the web and on the platform of a port, and the `haylen-headless` player and the `haylen-server` dedicated server on desktop. |
| `HAYLEN_BUILD_TESTS` | on when the engine is the top-level project | Builds the tests on desktop, and the GPU tests alone on the web, Android, iOS and tvOS. |
| `HAYLEN_BUILD_BENCHMARKS` | on when the engine is the top-level project | Builds the benchmarks of [`engine bench`](#engine-bench) on the desktops, on Android, on iOS and on tvOS, where the sprite and content benchmarks build on the desktops alone. |
| `HAYLEN_CPP_TEMPLATE` | empty, and `templates/cpp/src/App.cpp` in the root project | The source of a starter C++ app, which the tests build as the program `haylen-cpp-template` of the headless player with the compile settings and the pool of links of the engine, so a change of the public API that breaks the app fails the build of the tests. |
| `HAYLEN_CPP_TEMPLATE_3D` | empty, and `templates/cpp-3d/src/App.cpp` in the root project | The source of a starter C++ app that draws in 3D, which the tests build as the program `haylen-cpp-template-3d` in the same way. |
| `HAYLEN_BUILD_TOOLS` | on when the engine is the top-level project | On desktop hosts, builds the content tool `haylen-content` with its libraries `haylen-content-releases` and `haylen-content-tool` and the model tool `haylen-model` with its library `haylen-model-tool`. The tests link those libraries, so they build them too. |
| `HAYLEN_PLUGIN_<ID>` | on | Builds the [optional built-in plugin](../core/plugins.md#optional-built-in-plugins) of the id as a static library of its own, such as `HAYLEN_PLUGIN_PHYSICS3D_JOLT` for `haylen.physics3d.jolt` into `haylen-physics3d-jolt`. A plugin whose option is on while the option of a plugin it builds on or whose code it calls is off stops the configuration with both options, and the tests, the GPU tests and the benchmarks need every option on, while the content tool needs `HAYLEN_PLUGIN_GLTF`, `HAYLEN_PLUGIN_GRAPHICS3D`, `HAYLEN_PLUGIN_PHYSICS3D` and `HAYLEN_PLUGIN_PHYSICS3D_JOLT`. The objects `haylen-built-in-plugins` and `haylen-built-in-modules` define the lists of every plugin that the build holds for its players, tests and benchmarks, and the engine library of an SDK merges every plugin library of the build. |
| `HAYLEN_BUILD_SDK` | off | Merges the engine into the SDK that `cmake --install --component haylen-sdk` installs, which the engine ports turn on. |
| `HAYLEN_SDK_SHADERS` | on | With `HAYLEN_BUILD_SDK`, builds the shader packages of 3D with the SDK and installs them with it. The engine port of Android turns it off for every ABI but the first, since the packages are the same for all of them. |
| `HAYLEN_WEB_DYNAMIC_RUNTIME` | off | Builds the [dynamic runtime](#loading-the-engine-parts-of-plugins) of the web SDK, whose objects are all position-independent code, which the engine port of the web turns on for `--dynamic-runtime`. |
| `HAYLEN_BUILD_FRAMEWORK` | off | On Apple platforms, with `HAYLEN_BUILD_SDK`, merges the engine and the runtime into the `libhaylen.a` of one slice of `Haylen.xcframework` and the Lua layer with the Lua player into the `libhaylen-lua.a` of `HaylenLua.xcframework`, which the `haylen-framework` component installs with `haylen-apple.json` and the CMake package of native libraries. |
| `HAYLEN_ENABLE_COVERAGE` | off | Instruments the engine and the tests with LLVM coverage. It needs Clang. |
| `HAYLEN_SANITIZERS` | `OFF` | The sanitizers of builds for this machine that do not use MSVC, a desktop or a port that builds with the compiler of this machine, such as the test port, and any other build stops with a sentence: `OFF`, `ADDRESS` for AddressSanitizer and UndefinedBehaviorSanitizer on the targets of the engine and AddressSanitizer on the libraries it compiles from the sources of the dependencies that read the bytes of apps, or `THREAD` for ThreadSanitizer on every C and C++ target of the build, dependencies included. |
| `HAYLEN_DEBUG_INFO` | `FULL`, or the variable `HAYLEN_DEBUG_INFO` of the environment | The debug information of the Debug and RelWithDebInfo configurations: `FULL` for a debugger, or `LINES` for the file and line of each instruction alone, which stack traces and sanitizer reports read, in objects about a third of the size. GCC takes `-g1` for it and Clang `-gline-tables-only`. MSVC has no format with lines alone, so its Debug objects carry no debug information with `LINES`. The Release configuration always compiles with the file and line of each instruction, and with MSVC with the full debug information that the PDB of an app needs, so the Release SDKs carry them into the [symbols of every release app](distribution.md#symbols-for-crash-reports), while the binaries that ship are stripped. The [CI workflow](testing.md#the-compiler-cache) sets `LINES`. |
| `HAYLEN_WARNINGS_AS_ERRORS` | off, or the variable `HAYLEN_WARNINGS_AS_ERRORS` of the environment | Fails the build of the targets of the engine on any compiler warning, through the `COMPILE_WARNING_AS_ERROR` property of CMake, which `haylen_enable_warnings` sets on each of them. The code of the dependencies never fails the build, as [warnings of dependencies](#warnings-of-dependencies) explains. The [CI workflow](testing.md#continuous-integration) turns it on for every build. |
| `HAYLEN_LINK_JOBS` | empty | The links that a Ninja build runs at once. Empty, the configure divides the memory of the machine by the memory that one link of the kind of build takes, as [links of large programs](#links-of-large-programs) explains, with one link at least, while the links of thin LTO through lld run one after another. A whole number sets the count, such as `1` on a machine whose memory other work shares. |
| `HAYLEN_BUILD_FUZZERS` | off | Builds the fuzzers `haylen-behavior-graph-fuzzer`, `haylen-bitmap-font-fuzzer`, `haylen-code-store-fuzzer`, `haylen-color-lut-fuzzer`, `haylen-content-fuzzer`, `haylen-exr-fuzzer`, `haylen-font-fuzzer`, `haylen-gltf-fuzzer`, `haylen-highlight-rules-fuzzer`, `haylen-hrtf-fuzzer`, `haylen-http3-wire-fuzzer`, `haylen-image-fuzzer`, `haylen-input-fuzzer`, `haylen-lobby-message-fuzzer`, `haylen-match-replay-fuzzer`, `haylen-message-framing-fuzzer`, `haylen-messagepack-fuzzer`, `haylen-navmesh-fuzzer`, `haylen-navmesh2d-fuzzer`, `haylen-ogg-fuzzer`, `haylen-opus-fuzzer`, `haylen-particles3d-fuzzer`, `haylen-physics-query-fuzzer`, `haylen-physics-shape-fuzzer`, `haylen-placeholder-fuzzer`, `haylen-point-octree-fuzzer`, `haylen-portable-state-fuzzer`, `haylen-prefab-fuzzer`, `haylen-qpack-fuzzer`, `haylen-quic-fuzzer`, `haylen-rich-text-fuzzer`, `haylen-shader-package-fuzzer`, `haylen-sound-fuzzer`, `haylen-spz-fuzzer`, `haylen-state-graph-fuzzer`, `haylen-state-packet-fuzzer`, `haylen-timeline-fuzzer`, `haylen-udp-packet-fuzzer`, `haylen-vector-image-fuzzer`, `haylen-vertex-animation-fuzzer`, `haylen-vorbis-fuzzer`, `haylen-webtransport-wire-fuzzer` and `haylen-zip-package-fuzzer`, and instruments every target for libFuzzer and AddressSanitizer. It needs a Clang that links libFuzzer, which Apple Clang does not ship. |

The workspace `CMakeLists.txt` at the root of the repository is the project `haylen-workspace`. It adds `engine/` and turns the player, the tests, the benchmarks and the host tools on. The function [`haylen_add_app`](embedding.md#haylen_add_app) builds the binaries of apps.

### Names of targets and files

Every CMake target, project and install component uses dashes, such as `haylen-engine`, `haylen-runtime`, `haylen-tests` and `haylen-sdk`. So does every library, executable and other file that the build makes, such as `libhaylen-app.so`. An underscore appears only where a name must be an identifier, such as the CMake function `haylen_add_app` and the variable `HAYLEN_PLATFORM`. Projects reach the libraries through the aliases `haylen::engine` and `haylen::runtime`, as the [embedding guide](embedding.md#what-a-project-gets) lists.

### Settings of every build

The file `engine/CMakeLists.txt` sets two things for the engine and its dependencies in every configuration:

- The targets compile without the scan for C++ modules, through `CMAKE_CXX_SCAN_FOR_MODULES`, since neither the engine nor its dependencies use modules. So each source compiles in one step, without a second pass of the preprocessor before it.
- MSVC writes the debug information of Debug and RelWithDebInfo builds into each object, through `CMAKE_MSVC_DEBUG_INFORMATION_FORMAT`, instead of one PDB file that every compile of a target writes. So parallel compiles never wait for that file, and a compiler cache can keep the objects. The linker still writes the PDB of each program. The generated projects of apps and of dedicated servers on Windows build the same way, with the plugins that they compile. They compile the app and the engine parts of its plugins for the C runtime of the configuration of the engine SDK, through `CMAKE_MSVC_RUNTIME_LIBRARY`, since a program holds one runtime. So a Debug app on the Release SDK links the Release runtime.

The tooling configures the CMake trees of apps the same way: the generated projects of the desktops, the web and Android, and the native libraries of apps and plugins. They compile without the scan for C++ modules too, so app code and native libraries do not use modules. With the scan on, CMake 4.5 and newer give every target the module `std` of the standard library that it finds. For the compiler of the Android NDK, that is the library of the host, which the NDK cannot compile.

A compiler cache, such as ccache, speeds up builds that compile the same sources again. CMake runs every compile through the launcher that the environment variables `CMAKE_C_COMPILER_LAUNCHER`, `CMAKE_CXX_COMPILER_LAUNCHER`, `CMAKE_OBJC_COMPILER_LAUNCHER` and `CMAKE_OBJCXX_COMPILER_LAUNCHER` name when it configures a build tree, so the commands of `haylen` use a cache once they name it:

```sh
export CMAKE_C_COMPILER_LAUNCHER=ccache CMAKE_CXX_COMPILER_LAUNCHER=ccache CMAKE_OBJC_COMPILER_LAUNCHER=ccache CMAKE_OBJCXX_COMPILER_LAUNCHER=ccache
haylen engine test
```

Only the compiles of a tree go through the launcher. The commands of `haylen` take it out of the environment of the configure and hand it to CMake in the file `haylen-launchers.cmake` of the tree, since CMake would otherwise run its probes of the compiler through it too. A probe asks the compiler for its own folders, such as those of the system headers in the sysroot of Linux, and a cache that several trees share would answer it with the folders of the tree that stored the probe. CMake would then hand the folder of the system headers to the compiler a second time, before those of the C++ library, and the compile would stop at `'stdlib.h' file not found`. A project that configures its own trees with such a cache passes the launcher as `-DCMAKE_CXX_COMPILER_LAUNCHER` instead of the environment variable for the same reason.

Several trees, such as the worktrees of one machine, share the objects of a cache when it hashes a compile without the folder of its tree, as sccache does with the folders that `SCCACHE_BASEDIRS` lists. Such a cache must also give each tree the dependency file of a compile, the `.d` file of Clang and GCC that tells Ninja which headers an object follows, in the folders of that tree. A dependency file that named the headers of the tree that stored the object would make Ninja follow the headers of the other tree, so an edit of a header of this tree would never compile the object again and its link would take the stale object. sccache stores the dependency file without the base folder and gives it the folder of the tree that reads it from v0.22.0 on, the release that continuous integration pins. MSVC hands Ninja its headers through the output of `/showIncludes` instead of a dependency file, which sccache replays as the compile that stored the object printed it, so a Windows tree follows its own headers only with objects that a tree in the same folder stored. Continuous integration builds every Windows job in the same workspace, and a Windows machine that builds in other folders keeps a cache of its own for each folder.

### Links of large programs

A link of a large program takes several times the memory of a compile, such as `haylen-lua-tests`, which links the engine, the Lua layer and every test. AddressSanitizer, ThreadSanitizer, link-time optimization and the full debug information take more again. So a Ninja build runs its compiles with every job that `--jobs` gives it, and its links in the pool `haylen-link`, which `engine/cmake/haylen-link-jobs.cmake` defines through `JOB_POOLS` and `CMAKE_JOB_POOL_LINK`. The pool holds every link of a program, a shared library or a static library of the engine and its dependencies, the tests, the benchmarks and the tools.

The configure sizes the pool. It divides the memory of the machine, which `cmake_host_system_information` reads, by the memory of one link of the kind of build, and keeps one link at least. The memory of one link is the peak of the largest link of that kind with a third more for the compiles that run beside it, rounded up to a whole gibibyte. A link with AddressSanitizer counts the 9 GiB of the full debug information in every tree, so a machine of 16 GB links one test program at a time, since a hosted runner that runs out of memory loses its whole job, which costs more than a slower link. The cache variable `HAYLEN_LINK_JOBS` sets the count instead. The Xcode and Visual Studio generators have no pools, so they ignore it.

A Release link of thin LTO through lld is the exception, on Linux, Android and the web. It takes every processor by itself and leaves the code of the engine in [the cache of thin LTO](#the-cache-of-thin-lto) for the next program, so these links run one after another whatever the memory of the machine.

| Kind of build | Largest link | Peak | Memory of one link |
| --- | --- | --- | --- |
| AddressSanitizer and UndefinedBehaviorSanitizer with `HAYLEN_DEBUG_INFO` set to `LINES` | `haylen-lua-tests` | 5.0 GiB | 9 GiB |
| The fuzzers with `LINES` | Each smaller than `haylen-lua-tests` | Below 5.0 GiB | 7 GiB |
| AddressSanitizer and UndefinedBehaviorSanitizer, or the fuzzers, with the full debug information | `haylen-lua-tests` | 6.1 GiB | 9 GiB |
| ThreadSanitizer | `haylen-lua-tests` | 2.8 GiB | 4 GiB |
| Release with link-time optimization | `haylen-lua-tests` | 2.0 GiB | 3 GiB |
| Debug or RelWithDebInfo with `LINES`, or Release without link-time optimization | `haylen-lua-tests` | 2.1 GiB | 3 GiB |
| Debug or RelWithDebInfo with the full debug information | `haylen-lua-tests` | 2.6 GiB | 4 GiB |

The peaks come from lld 21 with Clang 21, and with GCC 15 for the trees of GCC, on Ubuntu on x86-64, measured as the largest resident memory of each link alone on a machine of 32 processors. A plain Debug link of `haylen-lua-tests` takes under a second with lld and about 15 seconds with GNU ld, and a link with AddressSanitizer about 3 seconds against a minute, while GNU ld takes up to half as much memory again.

A machine of 16 GB, such as a hosted runner of continuous integration, therefore links one program at a time with AddressSanitizer, two of the fuzzers with `LINES`, three with ThreadSanitizer and five in a plain Debug build. The [CI workflow](testing.md#the-compiler-cache) sets `HAYLEN_DEBUG_INFO` to `LINES`, so the objects that its compiler cache moves stay small.

### The cache of thin LTO

The link of a Release program optimizes the whole engine with the program, so it compiles thousands of modules to machine code. lld links the programs of Linux, Android and the web, and the function `haylen_thin_lto_options` of `engine/cmake/haylen-thin-lto.cmake` gives each of these links three options:

| Option | What it does |
| --- | --- |
| `--thinlto-jobs=all` | Compiles the modules on every processor of the machine. By default lld takes one thread for each physical core, which is half of the processors where each core runs two threads. |
| `--thinlto-cache-dir` | Keeps the machine code of each module in the folder `lto` of the build tree. |
| `--thinlto-cache-policy` | Bounds that folder to 4 GiB after every link, where the code that no link used for the longest time leaves first. |

The programs of one tree share the folder, so the second program finds most of the engine compiled, and a link after a change compiles only the modules that the change reaches. The build of the engine and `haylen_add_app` take the same options, so the Release build of an app gains the same way the second time.

The cache never changes a program. lld names each entry after the hash of the module, of what the module takes from others and of the options of the link, so a program is the same, byte for byte, with and without the cache. The folder stays in its build tree: no SDK, app or cache of continuous integration holds it, and `haylen engine clean` removes it with the tree.

The table shows the links of the player SDK, which are `haylen`, `haylen-headless`, `haylen-server`, `haylen-model` and `haylen-content`, and of the web player, on a hosted runner of 4 processors and 16 GB:

| Links | Empty cache | Full cache |
| --- | --- | --- |
| The five programs of the player SDK on Linux | 915 s | 20 s |
| The web player | 622 s | 184 s |

The largest link takes 3.6 GiB of memory on Linux and 4.2 GiB on the web, and the folder holds 843 MiB for the five programs and 479 MiB for the web player. A web link also runs `wasm-opt` and the scripts of Emscripten after lld, whose work no cache holds.

The linker of Apple platforms and the one of MSVC take none of these options, so their links keep no cache.

### Settings of release binaries

The file `engine/cmake/haylen-release.cmake` sets how every target of the engine and its dependencies compiles:

- Clang and GCC map the source folder of the engine, its build folder, the CPM cache and the folder of the prebuilt packages of Varn to `engine/`, `build/`, `deps/` and `packages/` in every path that a compile writes into an object: the file names that `__FILE__` writes, such as those that assertions keep, the file names of the debug information and of the coverage mapping. The debug information names the folder that each compile runs in, the build folder, as `.`. So no object names a folder of the machine that built it, an object of a source is the same in every folder, and compiler caches share the objects of every tree, as [paths in objects](#paths-in-objects) explains. MSVC has no documented mapping, so a Windows build keeps the full paths of its sources.
- Clang and GCC place every function and object in a section of its own, which `--gc-sections` drops when nothing calls it. Apple platforms skip this, because their linker strips dead code by atom.
- On Apple platforms the engine and the dependencies that CMake builds compile with hidden symbols, since an Apple executable exports every global symbol it holds. Varn hands that visibility to OpenSSL, which builds with its own build system, and turns off the attribute with which Poco marks the classes of its API for export, so neither keeps a visible symbol but the few routines that OpenSSL writes in assembly, such as `OPENSSL_cleanse` and `CRYPTO_memcmp`, which mark themselves global. The build of every slice of the Apple SDK checks this on its merged `libhaylen.a` and stops with the symbols it found when an object of OpenSSL that the compiler made, or anything of Poco, keeps a visible symbol. It tells the objects of the assembly of OpenSSL by their Mach-O header, which lacks the flag `SUBSECTIONS_VIA_SYMBOLS` that the compiler gives every object it makes. Only the instantiations of templates that the C++ library marks visible keep their symbols visible. Hidden symbols leave the exports of an app but stay global inside its link, so a static library that defines the same symbols, such as another copy of OpenSSL, does not link next to the engine. The code of an app keeps the default visibility, and the reference of [`native.findSymbol`](../lua-api/native.md#nativefindsymbolname) says what a search finds of an app on each platform and in each configuration.
- A Release build compiles with the file and line of each instruction, `-gline-tables-only` with Clang and `-g1` with GCC, and with the full debug information of `/Z7` with MSVC, which has no format with lines alone. So the libraries of the Release SDKs carry them into the [symbols of every release app](distribution.md#symbols-for-crash-reports), and the binaries that ship are stripped.
- A Release build compiles with link-time optimization wherever the compiler supports it, through `CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE`. That is thin LTO with Clang on Apple platforms, Android, the web and Linux. A Windows build compiles to machine code, since the intermediate code of MSVC makes a library of the engine larger than the 4 GB that a library of Windows holds. A Linux build with GCC, which only [the check of GCC](testing.md#the-check-of-gcc) makes, compiles to machine code, since lld reads the intermediate code of Clang and not the one of GCC.

With link-time optimization, the libraries of the SDKs hold the intermediate code of the compiler. The link of each app then optimizes the engine, its dependencies and the app as one program, and drops what the app never reaches. These facts go with the libraries:

- The debug information of MSVC is large, so the engine is four libraries, the core `haylen-engine`, `haylen-engine-ui` with the UI and the debug windows, `haylen-engine-2d` and `haylen-engine-3d`, and the target `haylen::engine` links all four. The Lua layer is three libraries, `haylen-lua`, `haylen-lua-2d` and `haylen-lua-3d`, which `haylen::lua` links. The SDK of Windows keeps them, the optional plugins and the dependencies as libraries of their own in `lib/haylen/`, while every other SDK merges them into the two libraries `haylen` and `haylen-lua`. Before MSVC archives a library of the engine, the build adds up its objects, and above 3.5 GB it stops with the name of the library. Then a part of the sources of that library moves into a library of its own. The largest one, `haylen-engine.lib`, takes 2.9 GB, and the whole Release SDK of Windows 16 GB, most of it debug information, which the link of an app moves into its `.pdb` file.
- An SDK holds code for the compiler that built it, so an app links it with the same compiler. Each slice records its `toolchain`, and the SDK of a target serves only the toolchain of that target.
- The slices of `Haylen.xcframework` hold machine code. Both `xcodebuild -create-xcframework` and `lipo` refuse libraries of LLVM bitcode, since Xcode stopped taking bitcode. So every app on Apple platforms, Lua or C++, links the engine with dead code stripping alone.

### The toolchain of Linux

Linux has one toolchain: Clang 21 or newer compiles the engine, its SDK, every app and every native library, lld links every program, and `llvm-ar` archives the intermediate code of Release builds. No other linker serves Linux, and a build never falls back to GNU ld. lld links a large program in a fraction of the memory and the time of GNU ld, as [links of large programs](#links-of-large-programs) measures, and reads the intermediate code of thin LTO, so the Linux SDK and the apps that link it are optimized as one program, as on Android, the web and Apple platforms.

The tooling hands every Linux tree the Clang and the Clang++ of the path: the trees of the engine through the options `CMAKE_C_COMPILER` and `CMAKE_CXX_COMPILER`, and the SDK of the desktop port, the generated projects of Linux apps, the native libraries, the engine parts of plugins and the consumer projects of `engine consumers` through the environment variables `CC` and `CXX`, where CMake reads only the languages of the project, so a project of C++ alone configures without a warning. A tree that other compilers configured starts again from nothing, since CMake cannot switch the compilers of a tree, and so does a tree whose compilers changed in place, as [the toolchain of a tree](#the-toolchain-of-a-tree) explains. The class `LinuxToolchain` of `tools/haylen/toolchains` finds `clang`, `clang++`, `ld.lld`, `llvm-ar`, `make`, which runs the build of OpenSSL, and `patch`, which applies the patches of the dependencies, and a missing one stops the command with the command of the package manager of the distribution that installs them, such as `sudo apt install clang lld llvm libclang-rt-dev make patch` on Debian and Ubuntu, `sudo dnf install clang lld llvm compiler-rt make patch` on Fedora, `sudo pacman -S clang lld llvm compiler-rt make patch` on Arch and `sudo zypper install clang lld llvm make patch` on openSUSE. The command `haylen doctor` lists the six tools with their versions. The package `libclang-rt-dev` holds the runtimes of the sanitizers.

Clang 21 is the oldest Clang that compiles the engine, the Clang of Ubuntu 26.04 that continuous integration compiles with. Clang 18, 19 and 20, such as the Clang 18 of Ubuntu 24.04, refuse a call of `std::optional::emplace` without arguments on a struct nested in a class whose members have default initializers, which the engine makes and the C++ standard allows. On a distribution whose package `clang` is older, install the packages of Clang 21 or newer with their lld and LLVM and make `clang`, `clang++`, `ld.lld` and `llvm-ar` of the path name them, since the tooling takes the tools of the path.

The engine itself checks the same at configure. Every link of a Linux build takes `-fuse-ld=lld`, which `engine/cmake/haylen-release.cmake` checks with `check_linker_flag`, and `haylen::engine` carries it to every program that links the engine, in a project that adds it or finds its SDK. A Clang build stops when CMake finds no `llvm-ar` and `llvm-ranlib`, and the SDK merges its libraries with `llvm-ar`, which indexes the symbols of the intermediate code. The slice of the Linux SDK records the toolchain `clang`, so the SDK selector refuses a slice of another toolchain with the toolchain it needs.

A build with ThreadSanitizer links the shared runtime of Clang, through `-shared-libsan` with the folder of the runtime in the path of each program, the folder of the builtins library that `--rtlib=compiler-rt -print-libgcc-file-name` names in every layout of the runtimes, since the static runtime defines the global allocation functions that the test programs and the benchmarks replace to count allocations, while the shared runtime lets the definitions of a program take its place, as the runtimes of GCC and of Apple platforms do.

GCC stays as a check of the warnings that only GCC raises, which [the check of GCC](testing.md#the-check-of-gcc) runs without linking. A tree that GCC builds and links, such as one that a developer configures by hand, links with lld too and compiles to machine code, since lld does not read the intermediate code of GCC.

### The sysroot of Linux

A Linux program starts only where the C library, glibc, is at least as new as the one it was linked with. A program linked on Ubuntu 26.04 asks for glibc 2.43, for the sake of a few math functions such as `acosf` that got a new version there, so it starts on no older distribution: Ubuntu 24.04 has 2.39 and Debian 13 has 2.41. So everything of Linux that ships builds against a sysroot instead of the machine, a folder with the headers and the libraries of a distribution with glibc 2.28. The programs then start on every distribution since 2018, such as Debian 10, Ubuntu 20.04, RHEL 8 and the runtimes of Steam, whatever machine built them.

| Part | Where it comes from |
| --- | --- |
| The C library, its headers and the headers of the kernel | AlmaLinux 8, whose glibc is 2.28. |
| The C++ library | The GCC 15 that AlmaLinux 8 builds for its own glibc, so the code of the engine takes the C++ library of a new compiler on the old system. The executable of an app and of a server links it statically, and a native library that links it dynamically asks only for the version of the distribution. |
| The window system, OpenGL, EGL, Wayland, D-Bus, IBus and udev | AlmaLinux 8. The engine links X11, Xext and Xrandr. SDL opens the other libraries, and the engine opens GIO, fontconfig, PulseAudio and GStreamer, while the app runs, so a system without one of them still starts the app. |
| libdecor, xkbcommon and the headers of XInput | AlmaLinux 10. They only load while the app runs, so their newer headers cost an older system nothing and give a newer one the window decorations of GNOME and the pinch of a trackpad. |

The file `engine/cmake/haylen-linux-sysroot.json` pins each package by its SHA-256 for x86-64 and ARM64. The class `LinuxSysroot` of `tools/haylen/toolchains` downloads them on the first build and unpacks what a build reads into `.tools/linux-sysroot-<key>-<architecture>`, which takes 60 MB, without a tool of the distribution and without the rights of an administrator. The folder also holds `haylen.toolchain.cmake`, the toolchain file that hands the sysroot to CMake, to `pkg-config` and to the build of OpenSSL, which takes it from the variable `CPPFLAGS`. A CMake project of your own that ships on Linux names the same file in `CMAKE_TOOLCHAIN_FILE`. CMake then finds headers and libraries in the sysroot alone, so a library of the machine never slips into what ships. A plugin that needs a library that the sysroot lacks, such as ALSA, [opens it while the app runs](../platform/plugins.md#libraries-of-linux).

The desktop SDK, the apps, the dedicated servers, the native libraries, the engine parts and the tests of plugins, and the consumer projects of `engine consumers` build against the sysroot. The trees of the engine tests, of the sanitizers and of the check of GCC never ship, and build against the machine, whose sanitizer runtimes need its own C library.

glibc 2.28 costs nothing against 2.31, the one of Debian 11 and of the older runtime of Steam: the versions between them only add functions that the C++ library replaces with its own, and a program always runs the code of the glibc of the machine it runs on.

### Paths in objects

Every compile of Clang and GCC, on every platform but MSVC, maps the folders of the machine to fixed names with `-ffile-prefix-map`: the folder of the project that adds the engine to the paths inside it, such as `templates/cpp/src/App.cpp` of the root project of the repository, the source folder of the engine to `engine/`, the build folder to `build/`, the CPM cache to `deps/`, both as its folder is given and, where that folder is a symbolic link, as its target, and the folder that `VARN_PACKAGE_CACHE` names, where Varn keeps the prebuilt packages of the dependencies that build with build systems of their own, such as OpenSSL, to `packages/`, and with `-fdebug-prefix-map` the folder that the compile runs in, the build folder, to `.`. A later map wins over an earlier one that matches the same path, so the files of the engine take `engine/` and the files of the build folder take `build/` in a project that holds them. So the objects of a source hold the same bytes in every folder, sccache shares the objects of the engine and its dependencies between worktrees, batch machines and continuous integration, and crash reports, assertions and sanitizer reports name the files of the repository, such as `engine/src/core/Engine.cpp`. A tree that builds OpenSSL itself compiles against the headers in its build folder, while a tree that takes the package of OpenSSL compiles against the headers of the package, so the objects that include OpenSSL differ between those two trees and match between trees that take the same package.

The compiles also map the folder of their toolchain where it lies outside the folders of the system, as `engine/cmake/haylen-prefix-maps.cmake` sets for the engine and for `haylen_add_app`. The Android NDK lies in the Android SDK of the person and takes `ndk/`. The folder of Emscripten in `.tools/emsdk/upstream`, with its sysroot and the headers of its Clang, takes `/emsdk`, the name under which Emscripten builds the sources of its own system libraries, so the source map of a page names every file of Emscripten under `/emsdk`, such as `/emsdk/emscripten/cache/sysroot/include/c++/v1/vector`. The toolchains of Apple platforms, Linux and Windows lie in folders of the system, such as `/usr` and the folder of Xcode.

Windows builds with MSVC are a known gap. MSVC documents no option that maps the paths that a compile writes into an object, so the objects of a Windows build keep the full paths of their sources and of their build folder, in the file names of assertions and in their debug information, and an object of a source differs from one folder to another. The engine uses no undocumented option of the compiler for it.

Two paths reach an object of Clang that no released option maps, since CMake hands the compiler the full path of each source. AddressSanitizer names each object that it instruments after the path of its source, and the intermediate code of link-time optimization keeps the path of its source as the name of its module. So the objects of a build with AddressSanitizer or of a Release build with link-time optimization name the folders of the machine, while their debug information and the programs that they link name only the mapped files. LLVM reviews the option `-fsanitize-prefix-map`, which maps the names of AddressSanitizer, and the engine adds it to its maps once a released Clang ships it. The verification of every Release build checks what reaches people: the shipped binary and its symbols name no folder of the machine that built them, as [symbols for crash reports](distribution.md#symbols-for-crash-reports) describes.

The compiles of an app map the folders of the machine the same way. The function `haylen_add_app` maps the compiles that CMake makes of the app, as [embedding](embedding.md) describes, and the tooling maps every other compile of an app: every compile of Xcode on Apple platforms, the native project of Android, which also builds the native libraries, and the CMake projects of the native libraries on Apple platforms and desktops. It names the SDK `sdk/`, the folder of the product, with the generated project and the trees of the native tools, `build/`, the folder of the app `app/`, the folder of each plugin `plugins/<id>/` and the folder of each compile `.`. Xcode takes the maps as `OTHER_CFLAGS` and `OTHER_SWIFT_FLAGS` on the command line of `xcodebuild`, which reach the targets of the project and the Swift packages of the plugins alike, after the flags that the targets give themselves. The native project of Android gives them to every target before it adds the native libraries, and the CMake project of a native library takes them through the option `CMAKE_PROJECT_INCLUDE`, so the project of a plugin needs nothing for them. A project that compiles sources from outside the app and its plugins, as the plugin `native-test` of the test project compiles those of `engine/tests/native/`, maps their folder itself with one more `-ffile-prefix-map` on its target. Clang takes the last map that matches a path and the Swift compiler takes the first, so each takes the deepest folder in its own order, and a plugin inside the folder of the app takes `plugins/<id>/`.

The Swift compiler maps the paths of its debug information with `-file-prefix-map` and names the folder of each compile with `-file-compilation-dir`. The linker also embeds the Swift module of the app into its dSYM, for the debugger, and a module keeps paths that no option of the Swift compiler maps: the search paths and options of its compile, the folder of each module that Xcode builds explicitly for it, such as the folder `SDKExplicitPrecompiledModules` of the derived data, and the path and the preprocessed contents of the bridging header. So the Release configuration keeps no search paths and options of the compile in a module, through `SWIFT_SERIALIZE_DEBUGGING_OPTIONS`, and builds the modules of the system implicitly from the prebuilt modules of Xcode, through `SWIFT_ENABLE_EXPLICIT_MODULES`, on the command line of `xcodebuild`, which reaches the Swift packages of the plugins too. The debug information of a release also points at no module of Clang in the derived data, whose folder is gone when somebody reads a crash report: `CLANG_ENABLE_MODULE_DEBUGGING` is off, so the Objective-C code describes its types itself, and the option `-no-clang-module-breadcrumbs` of the Swift compiler leaves out its references, so `dsymutil` looks for no file that is missing. A Debug build keeps the defaults of Xcode, with the search paths and options that the debugger reads, mapped through `-prefix-serialized-debugging-options`. The bridging header stays a public import, since the Objective-C classes of the plugins conform to its protocols, so its records stay in the module, a known gap that [symbols for crash reports](distribution.md#symbols-for-crash-reports) describes. No option maps the path that `#filePath` writes into the binary either. Every target compiles in the language mode Swift 6, where `#file` is the module and the name of the file, such as `HaylenApp/AppPlugin.swift`, so `fatalError`, `precondition`, `assert` and the traps of a forced unwrap name no folder. Code that writes `#filePath` keeps the full path of its file, which the verification of a Release build reports with the file that names it.

The test `ObjectPathsTest.ObjectsNameNoFolderOfTheMachine`, which `haylen engine test` runs with the tests of the trees whose compiler maps every path, Debug, RelWithDebInfo, ThreadSanitizer and Release without link-time optimization with Clang or GCC, fails when an object of the tree holds the folder of the repository, of the build tree, of the CPM cache or of the packages of Varn, and names each object with the path that it holds. It searches the bytes of the objects once for every folder, on every core, so it takes seconds. It reads the objects that the compile commands of the tree make, which a Ninja or Makefile build writes into `compile_commands.json`, so the objects of an earlier source folder of a dependency, which stay in the tree once a new version or patch of the dependency moves its sources, and the probes that CMake compiles while it configures stay out. A coverage build also compiles its coverage mapping relative to the folder `.`, and the tooling writes its report from the root of the repository, where the names resolve.

A debugger finds the sources of the engine as they are named when it starts at the root of the repository, where `engine/` lies. The files of the dependencies and of the build tree resolve through a map of the debugger, as the table shows for a build tree in `build/engine/linux-debug` and the CPM cache in `.cache/cpm`:

| Debugger | Setting |
| --- | --- |
| lldb | Start it at the root of the repository, or run `settings set target.source-map engine <repository>/engine deps <repository>/.cache/cpm build <repository>/build/engine/linux-debug`. |
| gdb | Start it at the root of the repository, or run `directory <repository>`, `set substitute-path deps <repository>/.cache/cpm` and `set substitute-path build <repository>/build/engine/linux-debug`. |
| Visual Studio | Nothing, since MSVC keeps the full paths of the sources. |

The verification of every Release build resolves the start of `haylen::core::Engine::frame` to `engine/src/core/Engine.cpp` and its line through these names, as [symbols for crash reports](distribution.md#symbols-for-crash-reports) describes.

### Cost of the line tables

The line tables make the Release SDKs larger and change their build time little. The binaries that apps ship stay the same, byte for byte in size, since the link strips them. The table lists the Release SDKs of one revision with and without the line tables. Linux, the web and Android built with 16 jobs on a machine of 16 virtual processors, and the Apple platforms with 4 jobs on an Apple silicon Mac.

| SDK | Without line tables | With line tables | Build time without | Build time with |
| --- | --- | --- | --- | --- |
| Linux | 491 MB | 817 MB | 375 s | 381 s |
| Web | 157 MB | 280 MB | 312 s | 308 s |
| Android, three ABIs | 3.91 GB | 1.25 GB | 923 s | 826 s |
| macOS desktop | 194 MB | 326 MB | 436 s | 465 s |
| iOS simulator slice of `Haylen.xcframework` and `HaylenLua.xcframework` | 186 MB | 522 MB | 762 s | 884 s |

The Android SDK gets smaller, because the toolchain file of the NDK compiles with the full debug information unless a build asks for less, and the Release configuration asks for the line tables alone. The Linux SDK grows the most in its desktop player, whose executable carries its own line tables. The slices of `Haylen.xcframework` hold machine code, whose line tables weigh more next to it than next to the intermediate code of link-time optimization.

### Shaders of the engine

The shaders of the engine live in `engine/shaders`, in the Haylen shader language, with the programs of 2D in `engine/shaders/2d`, those of 3D in `engine/shaders/3d` and those that every renderer shares at its top, and each source declares its variants with `@feature` and `@variants`, so the build lists no variant and the command line of the compiler never grows with them. The function `haylen_compile_shader` of `engine/cmake/haylen-shaders.cmake` compiles them with `haylen-shaderc` at build time into binary `.shader` packages. The packages of 2D, with `SYMBOL`, are embedded in the engine, and the packages of 3D are files of `share/haylen/shaders/haylen-shaders` of the build tree, which the SDK installs in the same place and which every app carries with the variants that its [features of 3D](../3d/rendering.md#features-of-3d) keep. The one exception is `library3d.glsl`, which draws nothing and only tells the check of [surface shaders](../3d/surfaces.md) the blocks of the shader library that no shader of the engine reads, so the engine embeds it and no app carries it. Every configure removes from that folder the packages whose source left the engine, through `haylen_keep_shader_packages` of `engine/cmake/haylen-shader-folder.cmake`, so a build tree holds exactly the packages of the current sources. A package holds the code of the shader languages of every API of `HAYLEN_GRAPHICS_APIS`, which `engine/cmake/haylen-gpu.cmake` lists in `HAYLEN_SHADER_LANGUAGES`:

| Graphics API | Shader languages |
| --- | --- |
| Metal | The three Metal languages, for macOS, iOS and the iOS simulator. |
| Direct3D 12 | DXIL of shader model 6.1, and HLSL 5 for older drivers. |
| Direct3D 11 | HLSL 5. |
| Vulkan | SPIR-V. |
| OpenGL core | GLSL 4.30. |
| OpenGL ES 3 and WebGL2 | GLSL 3.00 ES. |
| WebGPU | WGSL. |
| The API `port` of a port | The languages that its `SHADER_LANGUAGES` names, and the `port` target that the compiler writes with the shader tool of its `SHADER_COMMAND`, as the [guide to ports](../platform/ports.md#shaders) explains. |

The programs that draw into lit canvases take the feature `lit`, which `haylen/material.glsl` declares with the kinds of draw of every material, and those of the engine also `litcolors`, for a canvas that keeps the scene and the emission alone. The programs of 3D live in `engine/shaders/3d`, with the programs of the post chain in `engine/shaders/3d/post`: the mesh program declares a feature for each thing a surface reads, such as `uv`, `color`, `mask`, `shadows` and `transmission`, and the groups of its variants, and each tone mapping of the engine in `engine/shaders/3d/post/tone` compiles into the package `tone3d-<name>` with the thirty-two variants that `haylen/3d/output3d.glsl` declares, without and with each of the features `lut`, `auto`, `additive`, `layer` and `untoned`. A change of any file of the library writes every package again, and compiles only the stages whose code it reaches, since the compiler keeps the others in its [folder of stages](#the-shader-compiler).

Apple builds also compile the Metal code of these packages into Metal libraries. `haylen_compile_shader` passes `--metal-library` to the compiler for the Metal language of the kind of device of the build, at its minimum system version, and the compiler stores the library of each Metal source next to it in the package, so the libraries of the variants that an app leaves out leave with them. The kind of device is the platform that the SDK of the build records in its `SDKSettings.json`, such as `iphoneos` for iPhones and `iphonesimulator`, `appletvsimulator` or `xrsimulator` for the simulators, whose libraries take the language `msl-ios-simulator`, while the libraries of `xros` take the code of `msl-ios`. The compiler builds every library with each warning of the Metal compiler as an error. The Metal device loads the programs of the renderer from those libraries, as [load time](../graphics/shaders.md#load-time) explains, and a slice of the Apple SDK keeps the packages of 3D of its kind of device in `shaders/<slice>` of the SDK. The build of an Apple app passes the same option for the shaders of the app and its plugins, as `MetalLibraries` of `tools/haylen/shaders/` does.

The Debug configuration passes `--fast-compression` to the compiler, so its packages take less time to write and are about a sixth larger. The packages of a Release build are the smallest.

A Windows build in another configuration than Debug, on a Windows machine, gives the packages that the engine embeds the bytecode of their HLSL. `haylen_compile_shader` runs the compiler once more on each of those packages with `--hlsl-bytecode`, which makes the bytecode with the `d3dcompiler_47.dll` of the system and stores it next to the HLSL, so [Direct3D 11](../graphics/direct3d.md#bytecode-that-ships-with-an-app) compiles none of them when an app starts. The packages of 3D of the SDK carry the HLSL alone, since every variant of them would take hours, and the Release build of an app gives the bytecode to the variants that the app keeps.

### Captures of the shaders of the engine

A frame capture of a build shows the translated code of the shaders of the engine, such as their Metal or HLSL code, without the files and lines of the Haylen source. To step through the shaders of the engine in their own files, turn on the option `HAYLEN_SHADER_SOURCE_MAPS` in a Debug tree and build it again:

```bash
cmake -D HAYLEN_SHADER_SOURCE_MAPS=ON build/engine/macos-debug
haylen engine build
```

The build then passes `--source-map` to the compiler. The Metal and HLSL code of every package names the line and the file of the Haylen source of each statement, the SPIR-V carries the lines of its source, and the Metal libraries and the DXIL keep their debug information. The Release configuration carries none of it, whatever the option says.

The option is off by default because the Metal libraries and the DXIL hold those lines inside. With it on, a change that only moves lines, such as a comment at the top of a library, compiles them again for every stage that holds a line below it. With it off, such a change compiles no stage. Turn the option off again when the capture is done:

```bash
cmake -D HAYLEN_SHADER_SOURCE_MAPS=OFF build/engine/macos-debug
```

## Dependencies

Dependencies are declared with [CPM.cmake](https://github.com/cpm-cmake/CPM.cmake) in `engine/cmake/haylen-dependencies.cmake`. The file `engine/cmake/cpm.cmake` downloads CPM 0.43.2 and checks its SHA-256 hash. CPM keeps the sources in `.cache/cpm` under the top-level source folder, so several build trees share one download. Set `CPM_SOURCE_CACHE`, as a CMake variable or an environment variable, to keep them elsewhere.

Each library, font and table of data that the engine links names its license next to its declaration with `haylen_license` of `engine/cmake/haylen-licenses.cmake`, with its SPDX name, the file of the pinned source that holds the text and the targets that carry its code. Varn names the licenses of what it links the same way, and `engine/cmake/haylen-dependencies.cmake` adds them to those of the engine. The build takes every text from the source, so the repository keeps no copy, and the SDK installs them in `share/haylen/licenses/` for [the notices of an app](distribution.md#the-notices-of-an-app). A package without a license, a missing text and a license under the Mozilla Public License without the address of its source stop the configuration with a sentence that names them.

A patched package, such as SDL, keys its place in the cache with `haylen_patched_package_key`. The key is a hash of its archive and of the contents of its patches. So an edited patch downloads and patches the package again in every checkout, while checkouts in other folders share the same package. The patches are configure dependencies of the build tree, so the next build after a patch changes configures again and fetches the package under its new key.

| Package | Version | Notes |
| --- | --- | --- |
| nlohmann/json | 3.12.0 | Added first, so Varn reuses it and the build holds one copy. |
| Varn | commit `8ba1a92` | The scheduler without Lua, with the event loop, the worker pools, the log, data views, the HTTP client, the TCP sockets with TLS, the crypto primitives, archives, XML, dates, files and processes in the library `varn-runtime`, and the Lua runtime on it with the modules `async`, `http`, `socket`, `json`, `fs`, `zip`, `crypto` and the others in the library `varn-core`. `VARN_TARGET` is `cli` on desktop and Apple platforms, `android` on Android, `wasm` on the web and `port` for a port, which builds the drivers that the `VARN_DRIVERS` of its `haylen_port` names with the event loop `PUMP` unless it names another, sets `VARN_THREADS` from its `THREADS`, so the worker pools keep their threads under the pumped loop, and turns `VARN_FFI_CLOSURES` off for a port that does not allow `executableMemory`, so the module `ffi` makes no callback there. The `cli` target builds the two static libraries, and the engine links `varn-core`, which links `varn-runtime`. Varn picks the HTTP client of each platform itself: the Apple one on iOS, tvOS and Mac Catalyst, the Android one on Android and `fetch` on the web. Lua, libuv, zlib, libzip, Poco and OpenSSL come in through Varn, each pinned with its hash. Varn patches Poco with the program `patch`, so a non-blocking TLS socket sends on its next shutdown a close_notify alert that a full socket did not take, and the TLS server of Varn ends every session before it closes. OpenSSL, which compiles with its own build system, takes the compiler launcher of the build, so a compiler cache keeps its objects too: in its configure on most platforms, through a target that inherits the configuration of Android, whose compiler that configuration derives, and on the command line of `nmake` under MSVC, whose makefile quotes the compiler as one program. ThreadSanitizer builds tell Varn to keep the yields of Lua as exceptions, because the sanitizer cannot follow the `_longjmp` of a yield. Poco forces the library suffixes of its own naming into the CMake cache, such as `md` for the release libraries of MSVC, and Varn gives the cache back the suffixes it had once Poco is configured, so every later library, such as the native libraries that `native.load` finds by name, keeps the name of its target. |
| ngtcp2 | v1.27.0 | MIT license. The QUIC of the WebTransport clients and servers of the engine, which builds where Varn builds its TLS, on the desktops, the Apple platforms and Android, and not on the web, whose browser brings WebTransport, or for a port without the TLS of Varn. Only its static library builds, with its crypto layer `ngtcp2_crypto_ossl` on the API of QUIC of the OpenSSL 3.6.2 that Varn builds, so the engine holds one copy of OpenSSL, and with its own form of socket addresses, which carries the addresses that the UDP sockets of Varn report. Only `engine/src/net/quic/` and its tests include its headers. |
| libdatachannel | v0.25.0 | Mozilla Public License 2.0. The data channels of the [WebRTC sessions](../network/architecture.md#webrtc), which build where Varn builds its TLS, on the desktops, the Apple platforms and Android, and not on the web, whose browser brings WebRTC, or for a port. The engine compiles its sources into the library `haylen-datachannel`, without its media and its WebSockets, over the OpenSSL that Varn builds, and only the plugin `haylen.net.webrtc` links it. It carries the [patches](#patches) of `engine/cmake/patches`. An app that ships the plugin says in its [notices](distribution.md#the-notices-of-an-app) where the source of the library is, at the address of its pin with those patches of the repository of Haylen. |
| libjuice | v1.7.6 | Mozilla Public License 2.0, whose source the notices of the app name the same way, which the engine changes nothing in. The ICE of libdatachannel, which finds the way between two players through STUN and TURN servers, compiled into the library `haylen-juice` without its server. |
| usrsctp | commit `b80710d` | BSD license. The SCTP of libdatachannel, which carries the messages of the channels, from the fork that libdatachannel builds with, compiled into the library `haylen-usrsctp`. The project publishes no releases. |
| plog | 1.1.11 | MIT license, headers only. The log of libdatachannel, which the engine leaves silent. |
| SDL | 3.4.20 | zlib license. The release archive of SDL 3, with the [patches](#patches) of `engine/cmake/patches`. It builds as the static library `SDL3-static` with only its video, event and gamepad subsystems, since the engine plays sound through miniaudio and draws through its own devices. It opens the window, runs the frames and reads the input and the controllers on every platform but Android and the platforms of ports, which bring their own platform layer, and UIKit builds leave its gamepads out, since the engine reads the controllers of UIKit through GameController. Linux builds keep X11, Wayland and udev, whose libraries SDL loads when the app starts. |
| GameActivity | 4.4.2 | Android only, Apache 2.0. The AAR of `androidx.games:games-activity` from Google Maven, pinned by its hash. Its prefab folder holds the static library and the headers of the native side of GameActivity for every ABI, which the runtime links. The runtime defines the entry `GameActivity_onCreate` itself, so the runtime library of the Android SDK leaves out the native app glue of that static library, which defines the entry again for apps of `android_main`, and its merge fails unless exactly one member defines the entry. |
| Android Frame Pacing | 2.1.3 | Android only, Apache 2.0. The AAR of `androidx.games:games-frame-pacing` from Google Maven, pinned by its hash. Its prefab folder holds the static library and the headers for every ABI, which the Vulkan device links, and the library carries the classes of Java that it needs itself, so no Gradle project depends on it. |
| OpenXR SDK | 1.1.65 | Windows, Linux and Android only, Apache 2.0. The release archive of the OpenXR SDK of Khronos, whose loader builds as the static library `openxr_loader` without its API layers, tests and samples, with the JSON reader that it bundles. It finds the XR runtime of the system, which the [OpenXR guide](../xr/openxr.md) describes. |
| stb | commit `d14d46f` | Headers only. The engine compiles `stb_image` and `stb_image_write` alone, which decode and encode images, and none of its readers of fonts. |
| NanoSVG | commit `239e102` | Headers only. It reads SVG documents into curves and rasterizes vector images. It publishes no releases, so it is pinned to a commit of its default branch. |
| msdfgen | v1.13 | MIT license. Only its outlines and the distance to each of their edges, the cubic curves of CFF fonts included, compiled as `haylen-msdfgen`. The engine makes the distance fields of the glyphs from those distances itself. |
| HarfBuzz | 15.0.0 | Old MIT license. Its amalgamated source compiles as `haylen-harfbuzz` with `HB_MINI`, the OpenType shaper without the AAT and legacy shapers, together with its rasterizers of outlines and of color glyphs. It reads every font file, which it checks before it uses any of its tables, for the distance fields and for the faces of the system. The definitions `HB_NO_BITMAP` and `HB_NO_SVG` leave out the readers of bitmap and SVG glyphs, which the engine does not draw. |
| SheenBidi | v3.0.0 | Apache 2.0. The Unicode Bidirectional Algorithm and script runs, compiled from its unity source as `haylen-sheenbidi`. |
| libunibreak | 8.0 | zlib license. Line breaks and grapheme clusters of Unicode 17, compiled as `haylen-unibreak`. |
| PCRE2 | 10.50 | BSD 3-clause. The regular expressions of the searches of text, compiled from its sources as `haylen-pcre2` with its generic configuration: only its library of 8-bit code units, with Unicode and without its compiler of machine code, since some platforms let no app make memory that runs. Every match runs within a bound of steps, depth and memory, so a pattern that backtracks without end fails instead of holding a thread. Only the class `text::Pattern` of `engine/src/text/` includes its header. |
| SDL_GameControllerDB | commit `ad97771` | zlib license. Only its list of the mappings of controllers, a text file of which each desktop build embeds the lines of its own system, and Android those that know a controller by its USB ids. It publishes no releases, so it is pinned to a commit of its default branch. |
| BudouX | v0.10.2 | Apache 2.0. Only its Thai phrase model, a JSON file that the engine embeds to break Thai lines. |
| fast_float | v8.3.3 | Headers only. It parses floating point numbers on every platform, since `std::from_chars` for floating point needs iOS, tvOS and macOS 26. |
| miniaudio | 0.11.26 | Compiled as `haylen-miniaudio`, and the Vorbis decoder of stb in its `extras` folder as `haylen-stb-vorbis`, which only the plugin `haylen.audio.vorbis` links, with the [patches](#patches) of `engine/cmake/patches`. |
| Opus | v1.6.1 | BSD license. Only the sources that decode, in floats and in plain C, compiled as `haylen-opus`, which only the plugin `haylen.audio.opus` links. The engine reads the Ogg pages itself. The project tags its versions in its repository. |
| Box2D | v3.2.0 | With the [patches](#patches) of `engine/cmake/patches`. It picks its SIMD instructions when the app starts, AVX2 where the processor has it and SSE2 otherwise on x64, Neon on 64-bit ARM, plain math on 32-bit ARM and the SIMD of WebAssembly on the web. |
| Jolt Physics | v5.7.0 | The built-in backend of 3D physics, in single precision with 32-bit object layers and in its cross-platform deterministic mode, so a world steps to the same state on every platform, with the [patches](#patches) of `engine/cmake/patches`. Its own job system, profiler, object streams, asserts and GPU compute stay out, and its debug renderer builds into every configuration, since the debug drawing `physics3d` draws through it in every build while the drawing is on. It compiles with RTTI, since classes of the engine derive from its classes, and without exceptions, as Jolt ships, so every function that the engine hands Jolt is `noexcept`. It picks its SIMD instructions when it compiles: SSE4.2 and POPCNT on x64, Neon on 64-bit ARM, plain math on 32-bit ARM and the SIMD of WebAssembly on the web. Its precompiled header stays off, so compiler caches keep its objects. |
| Clipper2 | 2.0.1 | The polygon booleans, offsets and constrained triangulations of `math::Polygon2D`. A patch includes the header `iterator` in its core header, which uses `std::back_inserter` and which the standard library of Emscripten does not bring in through another header. |
| Recast and Detour | v1.6.0 | zlib license. The bake, the tiles, the queries and the parts of crowds of the navigation meshes of `haylen.navigation3d`, compiled from the sources of Recast, Detour, DetourCrowd and DetourTileCache as `haylen-recast`, since its project asks for a version of CMake that CMake 4 no longer takes. Polygon references take 64 bits and the query filter is virtual, so every source that includes its headers compiles with `DT_POLYREF64` and `DT_VIRTUAL_QUERYFILTER`. With the patches of `engine/cmake/patches` that keep the [shortcuts of the path search](#detour-any-angle-costspatch) to those that cost less and make the [vertex removal of the tile cache](#detour-tile-cache-vertex-removalpatch) safe on damaged layers, and that take the [angles of the avoidance and of the walkable slope](#recast-own-anglespatch) from the engine. |
| MikkTSpace | commit `3e895b4` | zlib license. The tangents of the 3D meshes of `graphics3d::MeshData3D`, in the convention that normal maps are baked in, compiled from its one source as `haylen-mikktspace`. It publishes no releases, so it is pinned to a commit of its default branch. |
| meshoptimizer | v1.3 | MIT license. The simplification of the levels of detail, the order of triangles and vertices for the GPU and the meshlets of `graphics3d::MeshTools3D`, the decoders of the compressed streams of glTF files of `gltf::GltfReader3D`, and the encoders of those streams and the quantization of the vertices that the model tool `haylen-model` writes, compiled from its sources as `haylen-meshoptimizer`. |
| Draco | 1.5.9 | Apache 2.0. The sources of its decoder of meshes, which its own build lists among the sources of the decoder, compiled as `haylen-draco-decoder` with the features of its default build, so `gltf::GltfReader3D` decodes the meshes of `KHR_draco_mesh_compression`. Its build writes the header of its features when it configures, so the engine writes that header with the features of the default build. The sources of its encoder of meshes compile as `haylen-draco-encoder`, which only the optional built-in plugin `haylen.gltf.draco` links, so an app carries them only when its `engine.add` names the plugin. |
| Manifold | 4.0.0 | Apache 2.0. The booleans of closed meshes, compiled from its sources as `haylen-manifold` without the warnings of the engine, since its project also builds bindings of other languages. `MANIFOLD_PAR` is -1, so it starts no thread of its own, and it compiles without its streams and its files. CMake writes its header `version.h` from its template when it configures, as its own build does. Only the optional built-in plugin `haylen.procedural3d.manifold` links it, so an app carries it only when its `engine.add` names the plugin. |
| xatlas | commit `f700c77` | MIT license. The charts of lightmaps that `graphics3d::MeshTools3D::unwrap` packs, compiled from its one source as `haylen-xatlas` with `XA_MULTITHREADED` at 0, since the unwrap runs on the job system of the engine and a page runs one thread. It publishes no releases, so it is pinned to a commit of its default branch. A patch includes the header `stdlib.h`, which its source uses for `realloc` and `qsort` and which the standard library of Emscripten does not bring in through another header. Another patch works out its angles without the C library and orders the numbers that it sorts in one way alone, so a mesh takes the same charts on every machine. |
| Basis Universal | v2_50_final_snapshot | Apache 2.0. Its transcoder, whose one source compiles as `haylen-basis-transcoder` without the warnings of the engine and without the tables of PVRTC, ATC, FXT1 and the two channels of EAC, which no device of the engine samples. `graphics::BasisTexture` transcodes the KTX2 textures of Basis Universal with it, in ETC1S, UASTC, UASTC HDR 4x4, ASTC HDR 6x6 and UASTC HDR 6x6, into the compressed format that the device samples. Its encoder compiles as `haylen-basis-encoder` without the warnings of the engine, without OpenCL and without its readers of image files, on that transcoder, and links into the model tool `haylen-model` alone, which writes the textures of apps in ETC1S, UASTC and UASTC HDR 4x4 with it, in BC7 with its encoder of BC7 and in BC6H with the encoder of BC6H of its transcoder. Two [patches](#patches) of `engine/cmake/patches` build both on the Zstandard of the engine and leave the readers of image files out of the encoder. |
| zstd | v1.6.0 | A static library for compressed Tiled layers and for the chunks of protected content. |
| libwebp | v1.6.0 | BSD 3-clause. Only its decoder, `webpdecoder`, without threads of its own, which `graphics::Image::decode` calls for still WebP images, lossy, lossless and with alpha, on every target, the web included. |
| Monocypher | 4.0.3 | BSD 2-clause or CC0. The authenticated encryption (XChaCha20-Poly1305), the hashes and key derivation (BLAKE2b) and the manifest signatures (Ed25519) of protected content, compiled from its two sources as `haylen-monocypher`. It is audited, has no dependencies and builds the same on every target, the web included. This release fixes a timing leak of its signatures. |
| Vulkan-Headers | v1.4.367 | Headers only, when `HAYLEN_GRAPHICS_APIS` holds `vulkan`. The Vulkan device compiles against them, so its build needs no Vulkan SDK. |
| volk | 1.4.350 | When `HAYLEN_GRAPHICS_APIS` holds `vulkan`, compiled as `haylen-volk`. It opens the Vulkan loader of the system when the app starts. |
| Vulkan Memory Allocator | v3.5.0 | When `HAYLEN_GRAPHICS_APIS` holds `vulkan`, compiled as `haylen-vulkan-memory-allocator`, with the [patch](#patches) of `engine/cmake/patches` that frees its empty memory blocks. It allocates the memory of the Vulkan device and finds the functions of Vulkan through volk. |
| V-HACD | v4.1.0 | BSD 3-clause. Headers only, compiled once as `haylen-vhacd` without the warnings of the engine and linked into the model tool `haylen-model` alone, which splits the triangle meshes of colliders into convex hulls for `haylen app bake collision`. It runs on one thread, since its threaded mode numbers its regions with a static counter that its threads share without a lock, which the thread sanitizer reports, and one thread makes the same hulls of the same mesh in every bake. Only desktop trees with the tools or the tests download it, and no app carries it. |
| TinyEXR | v3.5.0 | BSD 3-clause. Its C11 library compiles from the sources of its folder `src` as `haylen-tinyexr` without the warnings of the engine, with its own codec of DEFLATE, without threads of its own and without its backends of CUDA and Vulkan, which stay inert, and with the Zstandard of the engine through the [patch](#patches) of `engine/cmake/patches`. Only the model tool `haylen-model` links it, which converts every OpenEXR image under `content` of an app into the KTX2 texture of its light beside it whenever the app builds, so only desktop trees with the tools or the tests download it, no app carries it and no device reads an OpenEXR file. |
| astc-encoder | 5.7.1 | Apache 2.0. Only the sources of its core, without its command line, compiled as `haylen-astc-encoder` without the warnings of the engine and linked into the model tool `haylen-model` alone, which writes the textures of apps in ASTC and ASTC HDR with it. It compiles with the instructions of SSE4.2 and POPCNT on x64 and of NEON on arm64, which every build of the engine runs on, named for each architecture, since MSVC defines no macro that tells SSE4.2 and POPCNT. |
| Emdawnwebgpu | v20261130.202036 | MIT or NCSA license, with its C++ wrapper under BSD 3-clause. Web only, when `HAYLEN_GRAPHICS_APIS` holds `webGpu`. The port of Dawn that gives the web builds the C API of WebGPU, from the package of the release of Dawn, with the [patch](#patches) of `engine/cmake/patches`. Emscripten compiles it through its port file. |
| GoogleTest | v1.18.0 | When the tests build, on desktop or for the GPU tests of the web, Android, iOS and tvOS, and in the SDK of the desktops, whose test kit the tests of plugins use. |

Every package is pinned by the URL of a release archive, or of a commit archive for a project without releases, with its hash:

```cmake
CPMAddPackage(
  NAME clipper2
  URL "https://github.com/AngusJohnson/Clipper2/archive/refs/tags/Clipper2_2.0.1.tar.gz"
  URL_HASH SHA256=2a3693aceab4aed3e39b743e038d87701acc53cf05ed7b2013aab3e0aec5287e
  SOURCE_SUBDIR CPP
  OPTIONS "CLIPPER2_UTILS OFF" "CLIPPER2_EXAMPLES OFF" "CLIPPER2_TESTS OFF" "CLIPPER2_USINGZ OFF"
  SYSTEM YES
)
```

To add or update a package:

1. Point `URL` at the archive of its latest release. Varn is pinned by the archive of one commit, whose contents never change.
2. Compute the hash of that archive, such as with `curl -L <url> | shasum -a 256`.
3. Adopt the new API everywhere the engine uses it.

A package that Varn also uses goes before the Varn block, so the whole build resolves it once. Header-only sources use `DOWNLOAD_ONLY YES` and an interface library, like `haylen-stb`.

Two details of the packages that come through Varn need care:

- Varn builds OpenSSL with its own `make` as one step of the build. The step starts early, and most of the build waits for it. The tooling hands `make` the jobs of `--jobs` in the variable `MAKEFLAGS`, so OpenSSL compiles on every processor that the build may take. It removes `CMAKE_BUILD_PARALLEL_LEVEL`, which Varn would write into the tree when it is configured. On Windows the step runs one job, since `nmake` knows no other number.
- The headers of Poco ask MSVC to link every Poco library by its file name, such as `PocoFoundationmd.lib`. The SDK names each library after its CMake target, so an app that links the SDK would look for files that do not exist. Varn defines `POCO_NO_AUTOMATIC_LIBS` for Poco and every target that uses it, since CMake links the Poco libraries by their targets.

Three more notes hold for miniaudio. It manages the audio session on iOS and tvOS with Objective-C, so its implementation file compiles as Objective-C there. The Vorbis decoder in its `extras` folder, which compiles in a library of its own, decodes the Ogg Vorbis sounds of the plugin `haylen.audio.vorbis`, streamed ones too: the engine pushes the pages of the file into it and keeps its own index of them to seek, as the [audio guide](../audio/audio.md#seeking-in-streamed-sounds) explains. On Android the engine builds it with AAudio as its only backend, which miniaudio uses from Android 8.1 (API 27) on, because the first AAudio release of Android 8.0 has known faults. That is why the Android libraries of the engine need API 27.

### Warnings of dependencies

The engine builds without warnings. The code of a dependency is an exception, since only that dependency can act on it, and so are the [deprecated Android calls](#deprecated-android-calls) that the SDK offers no replacement for. Its warnings are ignored where they appear and nowhere else, so no warning of engine code is ever covered:

- The targets of a dependency that bring warning flags of their own, those of Varn, ngtcp2, SDL, the OpenXR loader, Box2D, Jolt Physics, Clipper2, Zstandard, libwebp and googletest, and the libraries that the engine compiles from the sources of a dependency, `haylen-recast`, `haylen-mikktspace`, `haylen-meshoptimizer`, `haylen-draco-decoder`, `haylen-draco-encoder`, `haylen-manifold`, `haylen-xatlas`, `haylen-basis-transcoder`, `haylen-basis-encoder`, `haylen-vhacd`, `haylen-tinyexr`, `haylen-astc-encoder`, `haylen-datachannel`, `haylen-juice` and `haylen-usrsctp`, build through `haylen_disable_warnings`, which drops those flags from the options and the flags of the target and turns warnings off for that target alone.
- The headers of every dependency reach the targets of the engine as system headers, through the `SYSTEM` of CMake, which Clang and GCC read as `-isystem` and MSVC as `/external:I` with `/external:W0`.
- A warning that the code of a dependency still raises, at the link or in the code generator, is turned off by the narrowest flag of that link or around that code, as the table lists.

| Dependency | Warning | Where it is off and why |
| --- | --- | --- |
| Clipper2 | C4702 of MSVC, unreachable code | The headers of Clipper2, which the engine includes only through `engine/src/math/Clipper2.hpp`, between `#pragma warning(push)` and `#pragma warning(pop)`. The code generator of MSVC reports the clamp that the inline `CheckPrecisionRange` of Clipper2 keeps after a call that always throws, and `/external:W0` does not cover the warnings of the code generator. MSVC keeps the state of such a warning that a function definition starts with, so the functions of the engine keep the warning. |
| libdatachannel | C4996 of MSVC with the note STL4029, a deprecated function | The target `haylen-datachannel` alone, through the define `_SILENCE_CXX20_OLD_SHARED_PTR_ATOMIC_SUPPORT_DEPRECATION_WARNING` in `engine/cmake/haylen-dependencies.cmake`. The library exchanges its transports through `std::atomic_load` and its siblings on a `std::shared_ptr`, which C++20 deprecates, and the header of MSVC raises the warning in the sources that call them, which `/W0` does not cover. |

### Deprecated Android calls

The Java of the Android library builds with every warning of `javac` and fails on any of them. A call or a constant of the Android SDK that `javac` or the Kotlin compiler marks deprecated stays only where the SDK that the engine compiles against offers no replacement on the Android versions that reach it. It sits below the check of the version that brings the replacement, in one declaration of its own with `@SuppressWarnings("deprecation")` in Java or `@Suppress("DEPRECATION")` in Kotlin, so the rest of its method keeps the warning, and a comment names the version. These are the only ones:

| Call | Where | Why it stays |
| --- | --- | --- |
| `PackageManager.getPackageInfo` and `queryIntentActivities` with integer flags | `HaylenRuntimeRequirements` | Android 13 brings `PackageInfoFlags` and `ResolveInfoFlags`, so Android 12L and older take the integer flags alone. |
| `InputDevice.getVibrator` | `HaylenGamepads`, for the rumble of controllers | Android 12 brings `getVibratorManager`, so Android 11 and older reach the motors of a controller only as one vibrator. |
| The keyboard mode `SOFT_INPUT_ADJUST_RESIZE` | `HaylenActivity`, for the height of the keyboard | Android 10 and earlier tell a window the height of the keyboard only in this mode, and the insets that replace it came with Android 11. |
| The trim levels `TRIM_MEMORY_RUNNING_CRITICAL` and `TRIM_MEMORY_COMPLETE` | `HaylenActivity`, for the low-memory warnings | The SDK of API level 37 deprecates every level but the hidden interface and the background with no replacement, which the SDK of API level 38 brings. |
| `CameraDevice.createCaptureSession` with a list of surfaces | `NativeDemoDevice` of the demo plugin of the test project, for the camera | Android 9 brings `SessionConfiguration`, so Android 8.1 opens a capture session only from a list of surfaces. |

### Lint findings that a platform requires

A finding of Android lint stays only where it contradicts a configuration that the documentation of the platform requires. The one element that holds it ignores it with `tools:ignore`, below a comment that names the requirement and links the page of the platform that sets it. These are the only ones:

| Finding | Where | Why it stays |
| --- | --- | --- |
| `ExportedService` | The media browser service of the plugin `music-car` of the sample `music-streaming` and the car app service of the plugin `rides-car` of the sample `ride-hailing` | The hosts of Android Auto and Android Automotive OS bind to these services, which the pages of the platform require to be exported without a permission. |
| `ExportedService` | The service of the plugin `home-watch` of the sample `smart-home` that takes the requests of the watch | Google Play services bind to this service, which [the page of the data layer](https://developer.android.com/training/wearables/data/events#filters) requires to be exported without a permission. |

### Unused names and values

The code of the engine, the samples and the templates gives no name to a parameter without use, and a branch of one platform that does not use a parameter is a definition of its own under the condition of that platform. No `[[maybe_unused]]` and no cast of a plain name to `void` hides a name, and a result that a call marks `[[nodiscard]]` is dropped on purpose only through `static_cast<void>`. The C plugins of the tests compile as C11, which names every parameter of a definition, so they cast a parameter without use to `void`.

### Patches

A change to the source of a dependency is a patch in `engine/cmake/patches/` that CPM applies. CPM applies the patches of each package in the order of its list in `engine/cmake/haylen-dependencies.cmake`. On Windows the patches take the `patch` that Git for Windows installs in its `usr/bin` folder, because many machines put the older `patch` of Strawberry Perl first on the path, which crashes on the patches of SDL. The cache path `PATCH_EXECUTABLE` names another one. Each patch below fixes one problem of the pinned commit.

#### varn-http-hold.patch

The HTTP client of Varn takes the decision of an interceptor as the value that its `prepare` returns, so a request leaves or is answered at once and an interceptor that renews an expired key has nothing to wait with. The patch hands `prepare` a function that the interceptor calls once with its decision, before it returns or later on the loop thread. The request changes until then, its deadline runs meanwhile, and a cancellation ends it as it ends any other request. The [holds of interceptors](../network/networking.md#interceptors) build on it.

#### sdl-uikit-presses.patch

SDL reads the keys of keyboards on iOS, iPadOS, Mac Catalyst, tvOS and visionOS through GameController while it knows a keyboard there, and through the presses of UIKit otherwise. GameController sees only the keyboards of the hardware, so the keys of Full Keyboard Access, Voice Control, Switch Control, remote control and UI tests never reach an app that reads the keys there. SDL also turns the arrows and escape of a keyboard into key commands of its view controller, drops the presses of remotes and game controllers while a keyboard is connected, and turns the swipes on the touch surface of the Apple TV remote into arrows, while the runtime reads that surface as the stick of the remote. The patch:

- Reads no keyboard through GameController and turns every press of UIKit into a key, the keys of keyboards from any source and the presses of remotes and game controllers, whether a keyboard is connected or not. A press whose key the app drops through its event filter goes on to UIKit, such as the Menu press of the Apple TV remote, or the Escape key of a keyboard of the Apple TV, while the app leaves the back button to the system.
- Makes the view of SDL the first responder once it is in a window, since UIKit hands the presses of a keyboard to the first responder. On tvOS, [GameController](https://developer.apple.com/library/archive/documentation/ServicesDiscovery/Conceptual/GameControllerPG/ControllingInputontvOS/ControllingInputontvOS.html) hands the buttons of the controllers to the app alone only while a view of its view controller is the first responder, and the presses reach the view through the focus. The hidden field of a text field takes the first responder while it edits and gives it back to the view when the editing finishes.
- Sends only the presses that reach the view as the first responder, and the release of each press it sent wherever UIKit delivers it. The presses that a text field that edits passes on go on to UIKit, which matches them with the key commands of the field, such as Tab, which moves to the next field, and Escape, which cancels the editing.
- Removes the key commands of the arrows and escape.
- Removes the swipe gestures of the Apple TV remote.
- Reads whether the joystick subsystem opened the Siri Remote only where SDL builds that subsystem, which the UIKit builds of the engine leave out.

#### sdl-uikit-status-bar.patch

SDL hides and shows the status bar through `UIApplication` whenever it creates a window or the window changes its border or fullscreen. Those calls do nothing while view controllers decide the status bar, which is the default of UIKit and the way the runtime applies [`window.setStatusBar`](../lua-api/window.md#windowsetstatusbarvalue), and iOS 27 logs a misuse at each of them. The patch removes those calls on iOS, iPadOS and Mac Catalyst, so the view controller of the window alone decides the status bar.

#### sdl-uikit-scene-launch.patch

SDL connects the scene of a UIKit app on iOS, iPadOS, Mac Catalyst, tvOS and visionOS without the window of the app. It covers the scene with a launch window of its own, which shows the launch storyboard, and it starts the app only after the connection, so the window of the app opens later and takes over from that launch window. The scene then shows a black frame, and the logo of the launch window can stand elsewhere than the logo of the cover of the runtime. The patch starts the app while the scene connects and leaves the launch window out. The engine runs SDL through its main callbacks, whose start returns once the app opened its window, so the connection waits only for that start, as the connection of any UIKit app waits for its window. The window of the app with the cover of the launch screen is then in the first frame of the scene, and the system fades it in over its own launch screen.

#### sdl-uikit-tvos-mouse.patch

SDL reads mice through GameController on iOS, iPadOS and tvOS only when the `Info.plist` sets `UIApplicationSupportsIndirectInputEvents`, which makes iOS tell the touches of a pointer apart from the touches of a finger. That key exists only on iOS and iPadOS, and tvOS has no such touches, so SDL logs at every launch of a tvOS app that the key is missing. The patch reads mice on tvOS without the key.

#### sdl-uikit-pointer.patch

SDL reads the buttons and the wheel of every mouse that GameController knows through GameController alone, on iPadOS, Mac Catalyst and visionOS, and drops the clicks that UIKit reports for the pointer meanwhile. GameController sees only the mice of the hardware, so the clicks of Voice Control, Switch Control, Mouse Keys, remote control and UI tests never reach the app through it. The patch keeps the lock state of the scene of the window from the notifications of UIKit. While the scene does not lock the pointer, the buttons come from the pointer of UIKit, which reports the clicks of every source, and the runtime reads the scrolls from UIKit through `HaylenScrollGesture`. While the scene locks the pointer, UIKit reports no pointer, so GameController reports the buttons, the wheel and the movement. On tvOS, which has no pointer of UIKit, GameController reports every mouse.

#### sdl-uikit-wait-event.patch

SDL calls the main callbacks of iOS, iPadOS, Mac Catalyst, tvOS and visionOS from a display link of its own at every refresh of the display, and ignores the value `waitevent` of the hint `SDL_HINT_MAIN_CALLBACK_RATE`, with which the main callbacks of the other platforms wait for events. The engine paces the frames of every Apple platform itself, through the display link of the layer of the window or a display link of its own, as the [frame rate](../core/architecture.md#frame-rate) describes, and a second display link of SDL would add up to a frame between the refresh and the frame that it plays. The patch makes the main callbacks honor `waitevent` there too: the display link of SDL pauses, and the main callbacks iterate once after events arrive, on the main run loop, so each frame of the engine wakes them with an event, as on macOS. They iterate in the common modes of the run loop, which hold the one in which UIKit follows a finger over a scroll view, so the app plays on while a person scrolls a native view. The view controller of SDL also starts a display link on displays past 60 Hz, which asks for up to 120 Hz and calls nothing without an animation callback. The patch takes it out, so only the display link of the engine tells the display how often it has to refresh.

#### sdl-web-page-keys.patch

SDL listens for the keys of the whole page on the window of the browser. So a page that hosts the app next to elements of its own, such as the editor of a website, could keep their keys from the app only by stopping them before they reach those elements. The patch skips a key whose time stamp the runtime names in `Module.haylenIgnoredKey`. The runtime does this for the keys of elements that are not the canvas, the page or the fields of the runtime, so those elements still hear them.

#### sdl-web-canvas-style.patch

SDL measures the CSS size of the canvas when a window opens. A canvas that the page sizes itself, such as the canvas of the web backend and of the default shell, which fill the page, keeps the size of the page, and SDL follows it. Any other canvas takes the size of the window in `haylen.json`, which SDL writes into its style at a pixel density other than 1. When a window closes at such a density, SDL writes a CSS size of one pixel on every canvas, also on one that the page sizes. So the next window on the canvas, such as the window of WebGL2 after WebGPU could not start in a browser without a WebGPU adapter, finds no size of the page, writes the size of `haylen.json` and never follows the page again. The patch writes that one pixel only on a canvas whose size SDL wrote itself, so a canvas that the page sizes keeps its style.

#### sdl-windows-composition.patch

The Direct3D devices compose a transparent window of Windows with the desktop through a swapchain of DirectComposition with premultiplied alpha. SDL creates every window with a redirection surface, which covers the visual of that swapchain. The patch creates the transparent windows that draw through neither OpenGL nor Vulkan with `WS_EX_NOREDIRECTIONBITMAP`, so the visual shows. The windows of OpenGL keep the redirection surface, through which SDL makes them transparent.

#### sdl-windows-key-repeats.patch

Windows merges the autorepeats of a held key that an app has not read yet into one key message and one character message, whose repeat count tells how many repeats they stand for. SDL sends one key down and one character for each message, so an app whose frames slow down hears fewer repeats than the keyboard makes, and a held Backspace deletes less than the settings of the system ask for. The patch sends a key down and a character for every repeat that a message counts, so the UI applies each repeat of the system once, as [`window.hasKeyRepeats()`](../lua-api/window.md#windowhaskeyrepeats) describes.

#### sdl-windows-click-place.patch

Windows makes the message of a mouse move only once no other message waits for the app, as [The Old New Thing](https://devblogs.microsoft.com/oldnewthing/20130523-00/?p=4273) tells. So when the mouse moves and clicks before the app reads its messages, as during a long frame or when an assistive tool or a remote desktop moves and clicks at once, the press and the release may come before the move. SDL gives a button the place of the last move that it heard, so such a click lands where the mouse was before. Each message of a button tells the place of the mouse itself, and the patch moves the mouse there first. A place that did not change sends no move.

#### sdl-x11-quick-clicks.patch

On X11, SDL hears every press and release of a mouse twice, once from the device itself and once from the virtual pointer that merges every device, and it counts on the state of the buttons to drop the second copy. The X server may deliver the press and the release of a quick click from the device before those of the virtual pointer. So a tap of a touchpad, a click that an assistive tool or a remote desktop makes through the XTEST extension, or a mouse that releases its button at once reaches the app as a double click. The patch remembers the last press and the last release that SDL took from a device, and drops the event of the virtual pointer with the same source, button and time, while a press of the virtual pointer whose device event SDL skipped still reaches the app.

#### sdl-x11-late-input-method.patch

On X11, SDL opens the input method that the variable `XMODIFIERS` names as the app starts, and asks Xlib to tell it when one comes later, such as one that starts again. Xlib finds the input method by the locale and the locale modifiers that are set at the moment of that question. SDL asks with those of the program, by which Xlib never finds it, so an app that starts before IBus, or that runs while IBus starts again, takes plain letters until it starts again itself, and nobody types Japanese, Chinese or Korean in it. The patch asks with the locale and the modifiers of the user, as SDL does when it opens the input method. SDL also hands the focus to the context of the input method only when the window gains it, so the patch hands it over when the context comes to a window that already has the focus.

Xlib writes its messages to a window of the input method, which is gone at once when the input method ends, and Xlib ends a program at the error of such a message by default. The patch lets the app go on, which learns of the end through the callback of Xlib. IBus and Fcitx, which most desktops use, talk to the app over D-Bus instead, as the patch `sdl-x11-dbus-input-method.patch` describes.

#### sdl-x11-child-windows.patch

On X11, a native view, such as a web view, is a child window inside the window of the app. While the pointer lies over it, the X server tells the window of the app nothing, and SDL keeps the last place of the pointer in that window. When the pointer comes back, SDL stores the new place before it compares it with the last one, so it finds no change and drops the motion. A click that follows without another motion, such as the one of an assistive tool, a remote desktop or a UI test, then reaches the app at the place where the pointer left its window. The patch stores the new place with the motion, so the app hears the pointer come back.

#### sdl-x11-dbus-input-method.patch

On X11, SDL hands the keys to an input method through XIM. Xlib waits there for the answer to each message without a bound, so an app stands still for good when IBus or Fcitx ends between a message and its answer, such as while it updates or starts again. Both of them also take the keys over D-Bus, the way that the known toolkits use. SDL has a client for it, which it uses on Wayland alone, and which held the app up to 300 milliseconds at each key, looked for the input method only as the app started, read the address of IBus from a file that IBus names in another way in a session of Wayland and sent the text of a key after the key that followed.

The patch gives X11 that client when `XMODIFIERS` names IBus or Fcitx, and makes nothing in it wait:

- The connection, the input context and each key are calls whose answers come while the messages of the bus run. SDL looks for the input method four times a second while it is not there, so one that starts later, or starts again, takes the next keys.
- A key that waits for its answer holds back the events behind it in the queue of Xlib, so the text, the keys, the modifiers and the clicks keep their order. All the keys of one frame together wait up to 4 milliseconds, and the rest go on in the next frame. An input method that does not answer a key within 300 milliseconds leaves it to the app and connects again.
- The text of the keys before one comes before that one.
- A key that the input method makes itself, such as the Backspace of a Vietnamese one, reaches the app.
- On Wayland, where the client serves the compositors that have no text input protocol, a key that the input method took never reaches the app, as on X11, so the Escape that drops a composition does not also leave the field. The repeats of such a key go to the input method too.
- An app outside a sandbox takes the bus of IBus itself, as the toolkits do, and the portal only inside one or with `IBUS_USE_PORTAL`.

Xlib still composes the dead keys and the Compose key of the locale, whose text goes to the app without another turn through the input method, and any other input method of X11 goes on through XIM.

#### sdl-wayland-output-names.patch

On Wayland, SDL names a display after the description or the model of its monitor, so two monitors of one model have the same name. It reads the name of each output that the compositor gives, such as `DP-1`, which stays with the connector of the monitor, and keeps it to itself. The patch publishes that name as the property `SDL_PROP_DISPLAY_WAYLAND_WL_OUTPUT_NAME_STRING` of the display, where the compositor names its outputs through `wl_output` version 4 or `xdg-output`, and the engine takes it as the id of the display.

#### sdl-wayland-press-serial.patch

On Wayland, a compositor moves a window only with the request `xdg_toplevel.move`, which names the seat and the serial of the press of a button that is still down, and it ignores a move of any other press. SDL keeps the seat and the serial of each press to itself, and moves a window only for the areas of its hit test, which it marks before the press and whose press it never hands to the app. So `window.startDrag()` cannot move the window from the press that the app hears. The patch publishes the seat of the left button as the property `SDL_PROP_WINDOW_WAYLAND_PRESS_SEAT_POINTER` of the window while the button stays down on it, and the serial of its last press as `SDL_PROP_WINDOW_WAYLAND_PRESS_SERIAL_NUMBER`, and the engine moves the window with them, through the toplevel of the frame of libdecor too, since its move is the same request.

#### sdl-web-pointer-times.patch

In the main-thread mode of the web, SDL hands the app the pointer events of the canvas with the moment it reads them, and only the last sample of a move, while the browser holds every sample of the screen since the last move with the time stamp of each. The speed of a finger, which the UI takes from the times of the samples, then follows the moments that the page delivers the moves, which the browser bundles into the frames of the page. The patch stamps every pointer event with the time stamp that the page gave it, by its age in the clock of the page as its handler runs, and hands SDL every sample that `getCoalescedEvents` coalesced into a move. The page reads the wheels and trackpads of the canvas itself, with their time stamps.

#### sdl-web-drops.patch

SDL listens for every drop on the canvas of a page and copies the files into the memory of the page, also while the app turns the events of drops off with `SDL_SetEventEnabled`. It reports the end of the drop before the browser read the files, so no file has the point where it fell. The patch adds these listeners only while the events of drops are on. The runtime turns them off on the web, and its page side takes the files of a drop the same way on the page and in the Worker mode.

#### sdl-web-quit.patch

SDL ends an app on the web with `exit` after it stopped its frames. The page keeps the module after the app quit, for the writes of its storage that still run, and disposes of it itself, so `exit` never ended the runtime, and in a Debug build it logged an error to the console for every app that quit as it should. The patch stops the frames alone, as the runtime of the Worker mode does, and the page tells the end of the app with its status through `onStopped`.

#### box2d-material-contacts.patch

Box2D recycles a contact between two shapes that moved less than about 5 centimeters or 11 degrees against each other since its last update. A recycled contact keeps its points and also the friction, restitution, rolling resistance and tangent speed it mixed from the shapes then. So a crate at rest on a belt that starts to run, or on a ramp that turns to ice, never feels the new material. The patch makes `b2Shape_SetFriction`, `b2Shape_SetRestitution` and `b2Shape_SetSurfaceMaterial` clear the recycling of every contact of the shape, so the next step updates those contacts with the new material.

#### box2d-point-in-polygon.patch

Box2D tells whether a point lies in a polygon from the distance between them, which it finds by search. For a point on a diagonal of the polygon, such as the center of a square, the direction of that search fades to round-off, and the search stops with a tiny distance instead of zero. So `b2Shape_TestPoint` reports the center of a box as outside it, and `world:queryPoint` misses the box. The patch first checks the point against every edge of the polygon, which finds every point inside it, and leaves the distance to rounded polygons whose rounding the point may lie in.

#### box2d-contact-listeners.patch

Box2D hands the pre-solve callback the points and the normal of a contact before the solver takes it, but not the friction and restitution that the contact mixed from its shapes, so a 2D [contact listener](../2d/physics.md#contact-listeners) can refuse a contact and never make it slippery or bouncy. The friction and restitution callbacks of a Box2D world are no answer: they are functions of the whole process with no context, so they cannot reach the listeners of one world, and they receive only the two friction or restitution values with the material ids of the shapes, not the bodies, the normal, the points or the speed of the contact that a listener decides by. A shape also asks for that callback only for the contacts that begin after it turns its flag on, so a listener that a world adds while bodies touch would miss them. The patch hands the callback the friction and restitution of the contact, which it may change until the next update of the contact, and makes `b2Shape_EnablePreSolveEvents` set the flag of every contact that the shape has and clear their recycling, so the next step asks the callback for them. A body whose recycling an app of Box2D turns off has the same gap, since a contact takes that flag as it begins, so a platform that becomes [one-way](../2d/physics.md#platforms-to-jump-through-and-drop-through) under a body at rest would never be asked again. The patch makes `b2Body_EnableContactRecycling` reach the contacts that the body has too.

#### box2d-snapshot-in-place.patch

Box2D writes the snapshot of a world into a growing buffer of its own and copies it into the memory of the caller afterwards, so every save allocates that buffer again and copies the whole image. A game that rolls back saves its worlds in every step, so a save must allocate nothing. The patch writes the image straight into the memory of the caller, and once that memory is full it only counts the rest, so `b2World_GetSnapshot` returns the size that a second call needs. A 2D physics world keeps that memory in its saved state, so a save into a state that kept its memory allocates nothing.

#### box2d-snapshot-restore-in-place.patch

Box2D restores a world from a snapshot by freeing every array, set, tree and solver set of the world and allocating them again at the sizes of the image. A game that rolls back restores its worlds whenever the input of another player arrives late, from whichever of its recent states that input names, so a restore must allocate nothing either, whatever the sizes of the states it alternates between. The patch reads the image into the memory that the world already holds, which keeps the largest size it reached. The bit sets and the arrays of bodies, parts, contacts, joints, islands, chains, sensors and solver sets grow only when the image holds more. The trees of the broad phase keep their nodes, and their proxies past the image join the end of the free list of the image, in the order that the growth of a tree hands them out, so new proxies take the ids that the world of the image gives them. The pair set of the broad phase keeps its items, and a larger set takes the keys of the image again, since its probe order follows its capacity and Box2D only asks it whether it holds a pair. An island or a solver set that the image leaves free holds no arrays, as Box2D frees them when it frees one, so the patch keeps their memory in the world and hands it to the islands and sets that a later restore needs again, up to as many arrays as the islands and sets of the world hold, and frees what remains when the world is destroyed.

#### box2d-joint-limits.patch

Box2D solves the motor of a slider, a hinge and a distance joint against the limits of the joint with the full speed of the motor, and it solves the limits softly. So a motor stronger than that softness carries the joint through its limit, and a motor without a most force or torque, the default of a 2D joint, never stops: a lift with a limit of 40 units stands past 500 after half a minute. The patch lets a motor drive at most as fast as the room that is left to the limit in the sub-step, so the joint comes to rest on the limit, and a motor that turns around leaves it at full speed. A joint past its limit, after a teleport or once the limits close in on it, comes back at the speed that the limit alone brings it back with, and its motor goes along with it instead of holding it outside. The motor of a wheel joint turns the wheel while the limits hold its suspension, so it needs no such bound. A motor also stops a distance joint without limits at the shortest length that Box2D knows. Box2D also ignores equal limits of a distance joint and holds its rest length there, so the patch makes the limits hold their length. The springs that drive a hinge, a slider and a distance joint toward a target lean on a limit in the same way, and a spring of 30 hertz with a target of 400 units rests at 112 against a limit of 40, so the patch makes a target past a limit count as the limit. The joint keeps the target that it was given, which holds again once the limits move. No issue of Box2D describes this, and its newest sources solve the motor the same way.

#### box2d-joint-enabled.patch

A joint of Box2D holds its bodies until it is destroyed, and a joint made again takes a new id and measures its angles and lengths from the pose that the bodies have by then. So a 2D joint could not let go and hold again, as a joint of 3D does with `enabled`. The patch gives every joint the switch `b2Joint_SetEnabled`. The solver passes over a joint that is not enabled, which applies no force, carries no load and reports no break, and the joint keeps its settings. The load of a joint that lets go is cleared, so it pushes nothing with an old load once it holds again. The bodies still share an island, so they fall asleep and wake together.

#### nanosvg-visibility.patch

NanoSVG hides the shapes whose `display` is `none`, but draws those whose `visibility` is `hidden` or `collapse`. A drawing program may leave such a hidden background behind a logo, which the vector images of the engine and the SVG pictures of the UI would then show. The patch hides those shapes too. As SVG defines it, a shape inside a hidden group shows again when its own `visibility` is `visible`, while a group whose `display` is `none` hides everything in it.

#### nanosvg-bounding-box-gradients.patch

A gradient of SVG lays itself out in the bounding box of its shape, unless it sets `gradientUnits="userSpaceOnUse"`. There a coordinate without a unit, such as `x2="1"`, is a fraction of the box. NanoSVG reads such a coordinate as a length of the document. So a gradient from `0` to `1` shrinks to one unit at the corner of the document, and the shape takes the color of one end of the gradient. The patch reads the coordinates, percentages and radii of these gradients in a unit square. Then it stretches that square over the bounding box of the shape after the `gradientTransform`, as SVG defines it. So a radial gradient on a wide shape becomes an ellipse.

#### nanosvg-style-bounds.patch

NanoSVG reads a style, such as the attribute `style` or the rules of a `<style>` element, one declaration at a time between semicolons, and trims the spaces at its ends. A declaration that holds nothing but spaces, such as the rule `.empty { }`, ends one byte past its text, so NanoSVG reads memory after the end of the style, as the fuzzer of the vector images shows. The patch trims each declaration and each name inside its own bytes.

#### harfbuzz-shared-pool.patch

A list of HarfBuzz that cannot grow hands back an item of a pool of memory that the whole process shares, and `Crap` clears that item each time code asks for it. The function `push_or_fail` asks for it after every push only to compare its address, so the rasterizer of HarfBuzz writes to the shared pool for every edge of a glyph. The engine rasterizes glyphs on several workers at once, so those writes race, as ThreadSanitizer reports. The patch compares the address of the pool without writing to it.

#### jolt-x86-instructions.patch

Jolt picks the x86 instructions it compiles with from the generator and the machine that builds, not from the target. It gives them to MSVC only under the Visual Studio generator, so a Windows build with Ninja compiles Jolt with SSE2 alone, and an x86_64 slice of an Apple platform built on an Apple silicon Mac takes no x86 flags at all. The patch picks the flags of MSVC by the architecture of its compiler and takes an x86_64 slice of an Apple platform as x86, so every build of one target compiles Jolt with the same instructions.

#### jolt-sanitizer-detection.patch

Jolt finds ThreadSanitizer and AddressSanitizer through `__has_feature` wherever a compiler or a header defines it, and through the macros of GCC only otherwise. The sanitizer headers of GCC define `__has_feature` as a macro that answers 0, so a source that includes one of them before Jolt, as GoogleTest does under ThreadSanitizer, sees no sanitizer, while the sources that include Jolt first see it. The inline functions of Jolt then compile two ways in one program, and the ones that take the fences that ThreadSanitizer refuses fail to build. The patch reads the macros `__SANITIZE_THREAD__` and `__SANITIZE_ADDRESS__` first, so every source sees the same sanitizers.

#### jolt-quadtree-buffers.patch

The broad phase of Jolt keeps the bodies of each of its layers in a tree, which it rebuilds in a step whenever a moving body leaves the bounds of its node, so a world whose bodies move rebuilds a tree almost every step. Each rebuild allocates the node ids and the centers it sorts with `new`, so a step of a world with moving bodies allocates memory. The patch makes both buffers once, for the most bodies of the world, when the broad phase starts, and each rebuild reuses them. A tree rebuilds only under the exclusive update lock of the broad phase, so one tree never rebuilds twice at once and its buffers are never shared. Adding bodies, which builds a small tree of the new bodies outside the steps, keeps its own buffer.

#### jolt-applied-impulses.patch

The solver of Jolt keeps the impulse that it applied along the normal at each point of a contact and the two impulses of friction of the contact as a whole, which it solves for each manifold and not for each point, and it uses them to start the next step, but it reads them only inside its contact constraints and offers no way to ask for them. The contact listener of Jolt runs before the solver, so a contact event can tell where two bodies touch but not how hard they press or how hard friction holds them. The patch adds `GetAppliedImpulses` to the contact constraint manager and to the physics system, next to `WereBodiesInContact`: it finds the manifold of two sub shapes in the read cache after the step and copies the normal impulse of each of its points, in the order of the points that the listener received, and its two impulses of friction. It changes nothing that the simulation does.

#### jolt-soft-body-step-buffers.patch

A soft body of Jolt gathers, in every step, the rigid bodies that its bounds overlap and the leaf shapes of each one, and it collects the leaf shapes of each body into a new list, which it copies into the list of colliding bodies and frees after the step. So a step of a soft body that touches or nears rigid bodies allocates memory for each of them, as a flag beside its pole and a cloth over the floor do in every step. The patch keeps the entries of the colliding bodies and sensors of each update with their lists of leaf shapes, emptied of their shapes so they hold no reference to them, and the next update collects into those lists, so an update allocates nothing once they grew. Only the update of the soft body itself touches its entries. Each step also copies the ids of the active soft bodies into a new list to sort them, and the patch keeps that list in the physics system, where the one job that prepares the soft bodies of a step refills it.

#### jolt-buoyancy-drag.patch

Jolt drags a body in water toward the velocity of the water, and it keeps the drag of a step from changing the velocity of the body by more than the speed the body has, so the drag never pushes the body past the velocity of the water. That bound holds only in still water. In water that flows, a body at rest has no speed, so the drag of the current never moves it, and a crate set down on a river stays where it is. The patch bounds the change by the speed of the body against the water instead, which is the bound the drag needs in still and flowing water alike.

#### jolt-anti-roll-bar-impulse.patch

An anti-roll bar of a Jolt vehicle turns the difference between the lengths of the suspensions of its two wheels into an impulse, its stiffness times that difference times the step, and hands it to the spring of each suspension as the bias of the spring. That bias is a velocity, which the spring turns into an impulse through its own softness, so a bar pushes with its impulse multiplied by `dt * (c + dt * k)`, where `c` and `k` are the damping and the stiffness of the suspension. A bar of a car with a common suspension of 1.5 hertz holds about 150 times its stiffness in newtons per meter, and a bar of a real stiffness, such as 20000 newtons per meter, overshoots and rolls the car over on flat ground. The patch divides the impulse by that factor, which multiplies it by the softness of the spring, so the bar adds its force to the force of the spring, as a shift of the rest point of the spring by the force over the stiffness, and holds the stiffness it names.

#### jolt-pulley-fixed-points.patch

A pulley of Jolt runs over two fixed points in world space, which it keeps in fields of its own with no way to read or change them, while every other joint keeps its points in the space of its bodies, where the joints that hold a body to the world move with the origin through the fixed body of the world. The patch adds the getters of the two points and a setter of both, so `world:shiftOrigin` moves the fixed points of every pulley with the rest of the world.

#### jolt-wheel-contact-position.patch

A wheel of a Jolt vehicle keeps the point of the world where it met the ground in the last step, which the app reads and Jolt gives no way to change. The patch adds its setter, so `world:shiftOrigin` moves that point with the rest of the world, and tire marks and dust that follow it stay where the wheel is.

#### jolt-joint-limits.patch

A hinge and a slider of Jolt hold limits anywhere in their range, and yet a debug build of Jolt stops at limits that leave out 0, the place where the joint was made, such as those of a sluice gate that never closes all the way. The patch keeps the checks that the limits stand in order and that those of a hinge lie within half a turn, and drops the one that they hold 0, so a debug build runs the joints that a release build runs.

#### jolt-small-inertia.patch

Jolt takes an inertia below about a millionth of a kilogram square meter for none and gives the body that of a sphere of one meter radius instead, so a die of 16 millimeters turns nine thousand times harder than it should, and a small knob whose place is locked never turns and stops a debug build. The patch keeps every inertia that is above zero on each axis, and where Jolt cannot work one out, it takes that sphere by the mass of the body also while its place is locked.

#### jolt-contact-cache-validation.patch

Jolt marks a body whose shape changed, so the next step finds its contacts again instead of taking them from the last step, and it takes the mark back only as that step ends. A state of a world that was saved before the change therefore restores a body that is still marked, and the steps after it differ in their last bits from those that ran after the save. The patch adds the call that takes the mark from one body, so a restored world marks exactly the bodies that were marked at the save.

#### jolt-rolling-brakes.patch

The vehicles of Jolt call a wheel locked as soon as its brake could stop the turning of the wheel alone within one step, which even a gentle brake can once the wheel turns slowly. A locked wheel then stands still while the ground passes under it, although it pushes the ground only with the torque of its brake, less than the tire could push, so a car that brakes softly drags its wheels over the last meters, and the tracks of a tank do the same. The patch lets the ground overcome the brake first and turn the wheel or the track with what is left of its push, as much as rolls it along. So a wheel under a brake that the tire grips against rolls with the ground and slows the vehicle by the torque of the brake, and it locks only under a brake that holds it with more than the tire can push. A track spreads the push over its wheels, so the ones that carry more take what a wheel in the air or on little load leaves, and a track that its brake only slows takes the torque of the brake once, where Jolt takes it from the track and then again from the ground. The controller of motorcycles builds on that of wheels, so it follows.

#### clipper2-iterator.patch

The core header of Clipper2 uses `std::back_inserter` without including the header `iterator`, which the standard library of Emscripten does not bring in through another header. The patch includes it.

#### clipper2-touching-holes.patch

Clipper2 rounds every crossing of two sides to its grid, a thousandth of a unit in the engine, so an outline that touches itself at a point may cross itself there by a hair. Clipper2 repairs such a crossing by cutting off the small triangle that it makes, and drops a triangle that winds the other way, since rounding usually leaves only slivers of that kind. A real hole that hangs on its outline by one point winds the other way too, so the repair can drop a hole of any size and fill it, such as the free half of a cell above a slope whose corner is drawn a little past its tile. The patch drops such a triangle only while it is at most two steps of the grid thick, and keeps a larger one as a hole of its own.

#### xatlas-standard-library.patch

The source of xatlas calls `realloc` and `qsort` without including the header `stdlib.h` that declares them, which the standard library of Emscripten does not bring in through another header. The patch includes it.

#### xatlas-same-charts.patch

The charts of xatlas come from the angles of triangles, which its source takes with the arc cosine, the arc tangent, the sine and the cosine of the C library. Their last bits differ from one system to another, so the same mesh takes other charts on another machine, and a light map baked on one machine does not equal the one baked on the other. The patch works out the same sines and cosines from the lengths and the dot products of the edges, which every system computes alike, and compares the ears of a polygon by a number that grows with their angle. The comparison that its source hands `qsort` also answers `0` for two numbers that are in order, as for equal ones, and each C library sorts such answers in its own way, which changes the order of the sums that place the vertices. The patch answers the three cases apart.

#### detour-any-angle-costs.patch

The path search of Detour can cast a ray from the polygon before the one it steps from, and when the ray reaches the next polygon unblocked, it takes that straight shortcut, which keeps paths across wide polygons straight. It takes the shortcut whenever the ray is clear, even when the ray crosses areas that cost more than the way around, so a filter that makes grass ten times as costly as a road still sends the path straight through the grass. The patch costs both ways and takes the shortcut only when it costs less, which changes no path over areas of one cost.

#### detour-tile-cache-vertex-removal.patch

The tile cache of Detour merges the polygons of a layer and removes the vertices between them, and the fuzzer of navigation meshes shows three faults in that removal on damaged layers. Before it removes a vertex, it gathers the edges around it, three numbers for each, in a buffer that holds only a third of the edges it lets through, so a vertex that many polygons share writes past the end of the buffer on the stack. Once it removed a vertex, it fills the hole that the vertex left with triangles even when the edges around it chain into fewer than three corners, so the triangles take corners from numbers that nothing wrote and give the polygons vertices past the end of the mesh. It also lays out the corners of the hole four numbers apart in a buffer of three numbers for each. The patch gives both buffers room for every edge and corner, gives up the removal once the edges fill their buffer, as the removal of the vertex itself already does, and leaves a hole of fewer than three corners unfilled, since it has no area.

#### recast-own-angles.patch

The agents of a crowd avoid each other by trying velocities on rings around the one they want, and Detour turns those rings with the cosine and the sine of the C library, which differ in the last bit from one system to another, so the same crowd drifts apart between the machines of a match. Recast finds the steepest walkable slope with that cosine too, so a ramp right at the limit is walkable on one system and not on another. The patch takes these numbers from the caller, in four fields of `dtObstacleAvoidanceParams` and in the cosine that `rcClearUnwalkableTriangles` receives in place of the angle, and the engine computes them with `math::Math`, which gives the same bits everywhere.

#### vulkan-memory-allocator-empty-blocks.patch

The Vulkan Memory Allocator keeps one empty memory block of each memory type once the last allocation in it is freed, so the next allocation does not make a block again. A block grows up to 256 MB, so after a burst of texture loads the memory stays with the app after its textures are gone, as about 200 MB did on a Galaxy A14 5G. The allocator offers no way to give that block back. The patch adds `vmaFreeEmptyBlocks`, which frees every empty block of the default pools and of the custom pools down to the minimum block count of each. The Vulkan device calls it some time after the last resource was released and when the system runs low on memory, as the [RHI guide](../graphics/rhi.md) describes.

#### emdawnwebgpu-map-records.patch

Emdawnwebgpu, the port of Dawn that gives the web builds the WebGPU C API, keeps a record for each mapping of a buffer under the address of the buffer, and forgets it when the mapping ends. The WebGPU of the browser lets a buffer be destroyed while its mapping is pending and then settles that mapping as aborted later. The C side has already let the buffer go by then, so a buffer made in between can take the same address, start a mapping of its own and lose its record when the aborted one settles. Its bytes then do not read, and the page throws from `wgpuBufferGetConstMappedRange` in the test `GpuLifetimeTest.LetsGoOfReadbacksBeforeTheirCopiesRan`, which drops readbacks before their copies run. The patch forgets the record of a mapping that ends only while it is still the record that this mapping made.

#### tinyexr-engine-zstd.patch

TinyEXR brings a copy of Zstandard of its own in its folder `deps/zstd`, with every function renamed under the prefix `tinyexr_zstd_`, for the compression ZSTD of OpenEXR. The engine already links Zstandard, so a second copy would only grow the model tool. The patch includes the header of the Zstandard of the engine in `src/exr_zstd.c` and calls its functions, which do the same, so the library compiles without the copy and links `libzstd_static`.

#### tinyexr-msvc.patch

The sources of TinyEXR hold four things that MSVC does not take. Its header `src/safec.h` asks `__has_c_attribute` about an attribute of Clang by its name with the prefix `clang::`, and MSVC takes only a plain name in that question, so the patch asks only Clang, the one compiler that has the attribute. The macro `_Take` of that header, which moves a pointer out of its place and leaves null there, is a statement expression, which MSVC does not have, so with MSVC the patch gives the macro a function that does the same. The count of threads in `src/exr_thread.c` is an `_Atomic int`, which MSVC takes only as an experimental option, so the patch declares it with `exr_atomic_long`, the atomic type that the library has for every compiler. The vector code of HTJ2K in `src/exr_jph_simd.c` calls `__builtin_ctz` and `__builtin_clz`, which only Clang and GCC have, so the patch finds those bits with `jph_clz32` of `src/exr_jph_block.h`, the function that the library has for every compiler.

#### ngtcp2-secure-clear.patch

The library ngtcp2 clears the secrets of a connection on Windows with `SecureZeroMemory`, which `windows.h` declares. Its own header brings the headers of Windows only for the socket addresses of the system, and the engine builds the library with its generic addresses, so nothing declares that function and no program that holds QUIC links on Windows. The patch includes `windows.h` in `lib/ngtcp2_str.c`, the one source that calls it.

#### ngtcp2-openssl-layer.patch

The library ngtcp2 builds a crypto layer for each TLS library that it finds, and QuicTLS and LibreSSL carry the names of OpenSSL. So its configure warns that the layers of both are missing even where it found OpenSSL and builds the layer of OpenSSL, the one that the engine links. The patch keeps those two warnings for a build that has no layer of OpenSSL either.

The layer of OpenSSL also ends a connection whose handshake OpenSSL paused so its owner can check the certificate of the server first. Apple systems and Android answer that question too slowly for the thread of the frames, so the engine asks on a worker. The patch lets the handshake wait, as it already waits for the next packet.

#### miniaudio-surround-vorbis.patch

The Vorbis decoder of stb, which miniaudio keeps in its `extras` folder, reads the residue of channels that the encoder coded together. It bounds that residue by the size of two channels, whatever their number, so a file of three channels or more lost a part of its sound and read the rest from the wrong place. The patch bounds it by the number of channels that the residue holds, as the specification of Vorbis does, so the 5.1 of a file plays as it was encoded. The test `StreamedSoundTest.PlaysEachChannelOfASurroundFileThroughItsSpeaker` plays such a file.

#### miniaudio-vorbis-partition-memory.patch

The same decoder keeps a table of the partitions of a residue on the stack while it decodes a packet. The size of a partition comes from the file, so a damaged file with partitions of one value asks for up to 8 MiB, more than the stack of a thread that decodes sounds. The patch takes the table from the heap once, as the headers of the file are read, so a file that asks for more memory than the device has fails to open. The test `VorbisStreamTest.DecodesAFileWhoseTableIsLargerThanTheStackOfAWorker` decodes such a file.

#### miniaudio-vorbis-damaged-files.patch

The same decoder trusts the counts that the headers of a file name. The size of the list of comments wraps around for a large count, so the decoder wrote its entries past a small block, and the values of a codebook wrap the same way and are then read from outside their block. A failed open freed entries of that list that nothing had set, and it left the temporary tables of a codebook behind. The patch counts sizes without wrapping and lets the headers of a file take 64 MiB together, which no encoder comes near. It sets the list before it fills it, and keeps the temporary tables where a failed open finds them. The decoder also played a packet without bytes as a packet of silence, and it gave the same answer for that packet and for a page whose bytes have not all arrived, so a sound could end there or lose its last frames. The patch passes such a packet, as it passes every packet that is no audio, and reports the missing bytes as the decoder does everywhere else. The tests `VorbisStreamTest.RefusesTheCountsOfDamagedHeaders`, `VorbisStreamTest.PassesAPacketWithoutBytes` and `VorbisStreamTest.GoesOnAfterADamagedPage` read such files, and the fuzzer `haylen-vorbis-fuzzer` starts from them.

#### libdatachannel-sctp-lock.patch

The SCTP of the data channels, usrsctp, runs its timers on a thread of its own, while the threads of libdatachannel send, receive and close. It guards its data with many locks, but it reads some values under another lock than the one they are written under, or under none. So a timer that goes off while another thread starts it again can act on half of its last values and half of the next ones. The patch puts one lock around every call of libdatachannel into usrsctp. It also runs the timers from a thread of libdatachannel under that lock, through the functions `usrsctp_init_nothreads` and `usrsctp_handle_timers` that usrsctp offers for it. The timers run until usrsctp is done with its last connection, and they stop under the same lock, since usrsctp then frees what a timer reads.

#### usrsctp-iterator-thread.patch

The function `usrsctp_init_nothreads` leaves the timers of usrsctp to its caller, but it still starts one thread, which tells every endpoint of an address that came or went. Each connection of libdatachannel brings such an address, so that thread reads the endpoints while the threads of libdatachannel write them under the one lock of `libdatachannel-sctp-lock.patch`. The patch starts no thread there, and `usrsctp_handle_timers` does that work under the lock of its caller instead.

#### libdatachannel-stored-calls.patch

A data channel that opens, closes or fails before anyone listens keeps that call and makes it once a callback is set. The assignment of the callback also copies the place of the kept call, outside the lock, so a channel that opens on another thread at that moment can lose its event. The patch gives the class an assignment of its own, which touches the kept call only under the lock.

#### basis-universal-engine-zstd.patch

The transcoder and the encoder of Basis Universal include the header of the copy of Zstandard that the project bundles in its folder `zstd`, for the KTX2 files whose levels Zstandard supercompresses. The engine already links Zstandard, so the patch includes the header of the Zstandard of the engine in `transcoder/basisu_transcoder.cpp` and in the three sources of the encoder that compress with it, and both libraries compile without the copy and link `libzstd_static`.

#### basis-universal-encoder-pixels.patch

The encoder of Basis Universal reads and writes QOI, PNG, JPEG and OpenEXR files through copies of QOI, jpgd, a PNG reader, miniz and TinyEXR that it bundles, while the model tool hands it the pixels that the engine decoded and reads OpenEXR through the TinyEXR of the engine. A second TinyEXR and readers that no call reaches would only grow the tool. The patch takes those includes out of `encoder/basisu_enc.cpp` and makes each function that reads or writes such a file fail with a sentence that names the file, so the library compiles without the sources of those copies, and the build turns its reader of Wuffs off with `BASISU_USE_WUFFS_LDR_LOADER`. Its copy of miniz stays, since the encoder measures how small its blocks compress with it.

#### basis-universal-damaged-files.patch

The transcoder of Basis Universal checks most of a KTX2 file and refuses a damaged one, but it asserts on some values that the file alone decides, so such a file ends the app of a development build, while a final build goes on with a value that means nothing. The patch makes each of these places in `transcoder/basisu_transcoder.cpp` and `transcoder/basisu_transcoder_internal.h` fail the transcoding, which the engine reports as a damaged file:

- A number of variable length that never ends, in the runs of ETC1S and of UASTC HDR 6x6.
- A block of UASTC HDR 6x6 that takes the endpoints of its neighbor for more than one partition, which no encoder writes.
- A level of UASTC or ASTC HDR whose size unpacked is not the one that the level index declares.
- A negative color in a solid block of ASTC HDR 6x6, which BC6H cannot hold.
- Global data of ETC1S shorter than its header, which the transcoder reads past the end of the file.
- Data of UASTC HDR 6x6 that names another size for its image than the header of the file, for which the transcoder makes up to a gigabyte of room before it compares the two.

It also lets the brightest half float, 65504, into the encoder of BC6H, which asserts that every color of a sound file lies below it. The decoder in the encoder library reads the same numbers of variable length, so `encoder/basisu_astc_hdr_6x6_enc.cpp` follows.

### Choices that need no patch

- The Android runtime asks EGL for the newest OpenGL ES version that the device declares in `ro.opengles.version`. The emulator creates a context of exactly the version an app asks for, while every context reports the newest version of the device. So a context of an older version would report features, such as the limits of OpenGL ES 3.1, that it rejects.
- The SDL platform layer enters the main callbacks of SDL with `SDL_RunApp` and `SDL_EnterAppMainCallbacks`, without the `SDL_main.h` header that renames `main`. So its entry points, `WinMain` on Windows and `main` on Linux and the web, return the exit status of the app, and the runtime never defines `main` on Apple platforms. The app calls `haylen_main` there, from the `main.m` of the Apple template of the backend.

## The desktop player

The `haylen` player is the runtime without a bundled app. It runs any package that its command line names, a folder or a zip:

```sh
build/engine/macos-debug/bin/haylen --dev ~/apps/my-game
build/engine/macos-debug/bin/haylen my-game.zip
```

The option `--dev` turns on development mode, as the [distribution guide](distribution.md) explains with every option of the command line. The target `player` of `haylen app run` passes `--dev-server` instead, the address of its development server. Without either, the player runs the package like a shipped app. Without a package on its command line, the player runs the folder `app/` next to it, or a zip of it named `app.zip`. A package that fails to load keeps the window open and shows the error.

The player, like every desktop app, exits with the status that the app quit with, which [`haylen.quit`](../lua-api/haylen.md#haylenquitoptions) sets. It exits with 0 when its window closes, and with 1 when its engine could not start.

The desktop SDK carries the player of apps as a host tool, which `haylen sdk build --target player` builds on macOS, or with the target of the system on Windows and Linux, and which the target `player` of every Lua app shares.

## Web builds

Web builds run on one thread, like Varn. So they need no `SharedArrayBuffer` and no cross-origin isolation. The site of an app names the headers that its server sends in `headers.json`, which isolate it only when a plugin or the app asks for it, and the command `serve` sends an opener policy for another folder only when `--coop` asks for one, as [serve](../reference/commands.md#serve) explains.

Audio reaches the browser through an `AudioWorkletNode`, which the page feeds over its message port, as the [audio guide](../audio/audio.md#sessions-and-interruptions) describes. Browsers offer `AudioWorklet` only to pages served over https or from localhost. The commands `serve` and `app run --target web` serve on `127.0.0.1` by default, so their pages play sound. Apps run on any other page too, without sound, as the [audio guide](../audio/audio.md#without-an-audio-output) explains.

The link options of a web runtime come from `haylen_link_runtime_platform` and from the GPU devices:

- Memory growth and a stack of 1 MB.
- IDBFS for user data.
- The scripts of the [runtime API](#runtime-api), which `--pre-js` links into the runtime script.
- The `emdawnwebgpu` port for WebGPU, the package of the release of Dawn that `engine/cmake/haylen-dependencies.cmake` pins, with [its patch](#emdawnwebgpu-map-recordspatch), which the web SDK installs and names to its users by its port file, and WebGL 2 alone through `-sMIN_WEBGL_VERSION=2` and `-sMAX_WEBGL_VERSION=2`, which the GPU devices of `haylen-gpu` hand on.

The engine target adds the native exceptions and the native `longjmp` of WebAssembly, `-fwasm-exceptions` and `-sSUPPORT_LONGJMP=wasm`. Varn compiles Lua as C++, so Lua errors unwind as exceptions and yields jump back to their resume. Every current browser runs both without help from JavaScript.

### Files of a web build

A web target produces `<target>.html`, `<target>.js`, `<target>.wasm` and, for apps, `<target>.data` in `bin/<target>/`. A step after the build, `haylen_setup_web_page`, copies more files next to them:

- The shell of the target as `<target>.shell.html`. That is the `WEB_SHELL` of `haylen_add_app`, or `engine/platform/web/shell.html` by default.
- `haylen-logo.svg`, the engine logo, which the default shell shows on its splash and as the icon of the page.
- `haylen-splash.css` and `haylen-splash.js`, the splash of the engine with its turn screen, which the default shell and the page of the web backend both load, as [changing the splash](distribution.md#changing-the-splash) describes.
- `haylen-audio-worklet.js`, the AudioWorklet processor of the audio output. The runtime loads it from the folder of its script through `locateFile`.
- `haylen-content-store.js`, the worker of the [content store](../content/content.md#the-web) of a protected release.
- `haylen-page.js` and `haylen-worker.js`, the page side of the runtime and the worker that runs the module in the [Worker mode](#hosting-the-runtime), which a page of that mode loads from next to the runtime script.

#### The shaders of 3D of a page

The folder `haylen-shaders/` of the web player holds the full [shader packages of 3D](../3d/rendering.md#features-of-3d) for a page that plays packages without shaders of their own, such as a web editor. A site that hosts such a page uploads the folder with the other files. The site of an app carries its own packages, so it neither holds nor asks for these files.

The files come in one set for each graphics API, `webGpu` and `webGl2`, and a page takes the set of the API that it draws through:

| File | What it holds | When the page downloads it |
| --- | --- | --- |
| `<api>.index` | What every package declares and the file that holds its code. | Before the first app that may draw in 3D starts, which waits for it for at most 15 seconds. An editor page asks for it as soon as its graphics device started. |
| `<api>.shaders` | The code of every package but the surface shaders. | When the app uses 3D. |
| `<api>-<surface>.shaders` | The code of one [surface shader](../3d/surfaces.md) of the engine, such as `webGpu-water3d.shaders`. | When the app asks for that surface, also while it plays. |

- An app whose `graphics3d.features` in `haylen.json` is an empty list downloads none of them, and any other app that draws nothing in 3D downloads the index alone.
- The views of 3D draw nothing until their files arrived, so the frame is incomplete and the splash of the app stays. The files with the code show in `onLoadProgress`.
- The page keeps each file for every app that it plays. The browser keeps the files with the code by the version in their addresses, and asks the server whether the index changed.
- A file that did not download fails the first use of 3D with a sentence such as `The shaders of 3D at "https://example.com/player/haylen-shaders/webGpu.shaders" did not download: The server answered 404 Not Found.`, which `onError` carries once. The next run asks for the file again.
- The code in the files is compressed already, so the server needs no compression for them. The files of WebGL2 are the larger ones, since its shaders read no storage buffers and come in more variants. Together, the two sets take about 43 MB on the server.

The web SDK holds the prebuilt web player, `haylen.js` and `haylen.wasm` with `haylen-audio-worklet.js`, `haylen-content-store.js`, `haylen-page.js`, `haylen-worker.js`, `haylen-splash.css` and `haylen-splash.js`, and its default shell as `haylen.html` with `haylen-logo.svg`. On request, it also holds the dynamic runtime, the player of a web editor, which loads the engine parts of plugins, as [loading the engine parts of plugins](#loading-the-engine-parts-of-plugins) describes. The web backend generates the site of an app around it from the page of `tools/haylen/platforms/web/template`, the loader that the [distribution guide](distribution.md) describes. Every build of an app links a runtime of its own, the target `haylen` of the CMake project `runtime/` of the site, with `haylen_add_app` against the web SDK. The site takes the runtime files that its page loads, the splash among them, and leaves out the shell of the target.

The runtime draws through WebGPU, or through WebGL2 where WebGPU does not start. The default shell of `haylen_add_app`, for a CMake project that builds a page itself, shows the splash of the engine that the [web loader](distribution.md#changing-the-splash) shows too, with its style and its class `HaylenSplash`, over the background `#101418`: the engine logo, a progress bar and the loading text with the percentage, which `onLoadProgress` of the runtime feeds while `<target>.wasm`, `<target>.data` and the package of the address download. The logo is an SVG inside the page, so the first paint shows it before anything downloads, and a copy of the shell without the element `#splash-logo` shows the bar and the loading text alone. A size that the server hides, as a compressed response does, turns the bar into a sweep without a percentage. The splash fades out with `onSplashEnded`, and an error before the app starts replaces the bar with its message and its details. A copy of the shell that `WEB_SHELL` names restyles it with the variables of the splash in a style after the link of `haylen-splash.css`. The package of the address downloads next to the module, and every download counts from its start, so the percentage only grows. The default shell reads two parameters of the address: `?graphicsApi=webGpu` or `?graphicsApi=webGl2` tries one of the two APIs first, by the names that `graphics.apiName()` gives them, and `?package=<url>` downloads a zipped package.

A custom `WEB_SHELL` keeps the `{{{ SCRIPT }}}` placeholder, where Emscripten inserts the runtime script.

### Page setup

A page defines `Module` before it loads the runtime script. The loader `tools/haylen/platforms/web/template/loader.js` of the web backend is the model for the pages of apps, and `engine/platform/web/shell.html` for a CMake project that builds a page itself.

| Field | Meaning |
| --- | --- |
| `Module.canvas` | The canvas that the app draws into. It must be a canvas element with an `id`. The runtime follows its size with a `ResizeObserver`, so the layout of the page decides the size at every density, and the window size of `haylen.json` sizes only a canvas whose size the page leaves to the runtime. A media query of the resolution of the screen tells the runtime when the density changes, such as when the window moves to a screen of another density, so the drawable keeps every pixel of the screen under the canvas. A canvas without area, such as one that the page hides with `display: none` or inside a hidden frame, keeps the app running without drawing or laying out, and the app draws at the right size once the canvas shows again. A canvas without area when the page loads holds the start of the app until it shows. In the Worker mode the page hands the canvas to the worker with `transferControlToOffscreen`, so nothing else draws into it. A canvas gives the context of one graphics API for good, so an app that [goes on with another one](../graphics/rhi.md#another-graphics-api) puts a new canvas with the same attributes and style in its place. Read `Module.canvas` again instead of keeping the element. |
| `Module.haylen.hosting` | Optional `worker`, which runs the module in a dedicated worker, as [hosting the runtime](#hosting-the-runtime) describes. The page then loads `haylen-page.js` instead of the runtime script. |
| `Module.haylen.runtimeUrl` | The address of the runtime script in the Worker mode, `haylen.js` next to the page by default. The worker `haylen-worker.js`, the audio processor and the worker of the content store load from next to it. |
| `Module.haylen.addresses` | Optional object with the address of each file of the runtime by its name, relative to the folder of the runtime script, such as `{"haylen-worker.js": "haylen-worker.js?v=5e884898da280471"}`. The names of the [shaders of 3D of a page](#the-shaders-of-3d-of-a-page) hold their folder, as `haylen-shaders/webGpu.index`. A page without it loads the files by their names, as the pages of CMake projects and of web editors do. A page with it names every file, and a file that it leaves out fails with a sentence that names it. The web loader sets it from the `config.json` of a release. |
| `Module.haylen.packageData` | Optional bytes of a zipped package, as an `ArrayBuffer` or a `Uint8Array`. The runtime keeps them as the file of the package, without a copy, and plays them instead of the bundled package. The web loader downloads `app.zip` with a progress bar and hands it over this way. |
| `Module.haylen.packageUrl` | Optional URL of a zipped package, used when `packageData` is not set. The runtime downloads it next to the module, before the app starts, and plays it instead of the bundled package. When the download fails, the runtime starts all the same and shows the screen of an app that did not load, with a sentence such as `The package at "https://example.com/apps/garden.zip" did not download: The server answered 404 Not Found.`, and `onError` carries the same sentence with the code `package`. An editor of the page then still runs another project with `loadZip` or `run`. An app without an `identifier` keeps its user data by the [whole address of its package](distribution.md#identifier), so an address whose query changes with every visit needs an `identifier` in `haylen.json` or a `storageNamespace` on the page. The default shell of C++ apps reads it from the `package` parameter of the address. |
| `Module.haylen.release` | Optional `{address, identifier, files}` of a protected release. The `files` are `{name, bytes}` of its manifests and its app domain, which the page downloaded and which go to `/app`. The `address`, such as `app/`, is where the shards of the content stay and download by range. The `identifier` of the app names its [content store](../content/content.md#the-web). The web loader sets it in release builds. |
| `Module.haylen.graphicsApi` | Optional `webGpu` or `webGl2`, the graphics API that the window tries first, as the player does with `--graphics-api`. Without it the runtime draws through WebGPU, or through WebGL2 where WebGPU does not start. The web loader and the default shell of C++ apps set it from the `graphicsApi` parameter of the address. |
| `Module.haylen.arguments` | Optional list of strings, the launch arguments of the app, which [`haylen.launchArguments`](../lua-api/haylen.md#haylenlauncharguments) returns. The web loader and the default shell of C++ apps set it from each `argument` parameter of the address, such as `?argument=--test&argument=PLG-016`. |
| `Module.haylen.development` | Optional `true` that runs the app in development, as the player does with `--dev`. Lua modules and assets that the page changes with `applyChanges()` then reload in place, as [hot reload](../core/lua.md#hot-reload) describes. |
| `Module.haylen.environment` | Optional object of strings by name, the variables of the environment of the module in development, which its program reads with `getenv`. The web loader sets it from the development environment of the plugins that the `config.json` of a Debug run of `haylen app run` holds. |
| `Module.haylen.projectBudget` | Optional `{files, bytes}`, the most files and bytes that the package of a project may hold, 4096 files and 268435456 bytes by default, as [editing the package](#editing-the-package) describes. |
| `Module.haylen.pluginList` | Optional address of the `haylen-plugins.json` of the site, which lists `{id, version, parameters, module}` for every plugin with a web module, in load order, with the `scripts` of its SDKs and its `userActivation` methods. The page side of the runtime reads the list, loads the scripts and imports those modules as soon as its script runs, while the module still downloads and compiles, resolving the path of each against the address of the list. It starts the plugin class that each exports in that order while the start of the app holds, as the [plugin guide](../platform/plugins.md#web) describes. The template loader names the list next to the page, and a page without it loads no web module of a plugin. |
| `Module.haylen.pluginLibraries` | Optional list of `{id, url, entry, processEntry, chooses, parameters}`, the side modules of the prebuilt engine parts of plugins, each with the id of its plugin, the address of its `libhaylen-plugin-<id>.so` and the entries that its `plugin.json` names, `entry`, `haylen_plugin_<id>`, and `processEntry`, `haylen_plugin_<id>_process`, at least one, with the services that the `choose` of the `engine` section of `haylen.json` gives the plugin of the process in `chooses`, empty by default, and the values of the parameters of the plugin over the defaults of its `plugin.json` in the object `parameters`, empty by default. A side module that does not download keeps the first app from loading in the same way, with a sentence that names its file and its plugin, and the apps after it run without the plugin. Only the dynamic runtime of the web SDK loads them, as [loading the engine parts of plugins](#loading-the-engine-parts-of-plugins) describes. |
| `Module.haylen.serviceWorker` | Optional address of the one service worker of the site, which the page registers as it starts and the web modules of plugins reach through `context.serviceWorker()`. The template loader names `haylen-service-worker.js` when plugins add scripts to it. |
| `Module.haylen.takeBrowserKeys` | Optional `true`, which gives the app the [keys of the browser](distribution.md#the-keys-of-the-browser). The web loader sets it from `platforms.web.takeBrowserKeys` of `haylen.json`. |
| `Module.haylen.storageNamespace` | Optional name that keeps the user data of the page in an IndexedDB database of its own, `/persistent/<name>`, as [hosting the runtime](#hosting-the-runtime) describes. Without it the user data lives in `/persistent`. The web loader sets it to the identifier of the app, so the apps of several folders of one domain keep databases of their own. One tab of the site uses a database at a time, as [the user data of a tab](#the-user-data-of-a-tab) describes. |
| `Module.haylen.appGroups` | Optional list of the app groups of the app, such as `["group.com.example.notes"]`, whose IndexedDB databases `/groups/<group>` the page loads before the app starts, each under a lock of the Web Locks API of its own, so `storage.shared` reaches them, as the [storage guide](../core/storage.md#app-groups) describes. The page of the web backend sets it from `storage.appGroups` of `haylen.json`. |
| `Module.haylen.developmentServer` | Optional WebSocket address of the development server that `app run --target web` starts, such as `ws://127.0.0.1:8000/haylen/development?token=<token>`. The server pushes every file saved in the app to the page. The runtime connects to it only when `Module.haylen.development` is `true`. |
| `Module.haylen.wasmModule` | Optional `WebAssembly.Module` of `haylen.wasm`, which a page that downloads the module itself, such as the web loader, compiles with `WebAssembly.compileStreaming` while it arrives. The runtime runs it in either hosting mode, downloads nothing and lets go of it. |
| `Module.instantiateWasm` | Optional function that receives the imports of the module and a callback. It instantiates `haylen.wasm` itself and passes the instance to the callback. |
| `Module.preRun` | Functions that run before the app starts. |

None of the package fields turns on development mode. Only a page that sets `Module.haylen.development` runs in development. The template loader sets it only for the `development` entry of `config.json` that `app run --target web` writes.

Before the app starts, the runtime mounts IndexedDB at `/persistent`, or at the folder of the storage namespace, for user data and loads it. It also reads what the browser tells about the device through `navigator.userAgentData` and the Battery Status API, which answer asynchronously.

### Runtime API

Two scripts make the runtime, each made of classes and one line that installs them. The engine side, `engine/platform/web/haylen-runtime.js`, is the class `HaylenRuntime` in `Module.haylenRuntime`, the one object that the engine calls, with its parts, such as `HaylenEditorHost` and `HaylenMixer`. It holds what needs the memory and the exports of the module: the calls into the engine, the editor contract, the WebSockets of the app, the content store, the downloads, the user data, the mixer of the audio outputs, the pictures of videos, the pushes of streams and the losses of the WebGL2 context of the canvas, which it lets the browser restore, as the [RHI guide](../graphics/rhi.md#lost-devices) describes. The page side, `engine/platform/web/haylen-page.js`, is the class `HaylenPage` in `Module.haylenPage`, with its parts, such as `HaylenTextFields` and `HaylenPageAudio`. It holds what needs the document: the input, the text fields, the overlay, the mirror of screen readers, the clipboard, fullscreen, the pointer and wake locks, the video elements, the windows of outputs, the audio contexts and the web modules of plugins. Both are linked with `--pre-js`, the engine side first, and in the Worker mode the page loads the page side alone. The two sides meet through declared objects: on the page the runtime calls the `HaylenPage`, and in the Worker mode a `HaylenPageLink` in the worker posts the same calls to the page, whose `HaylenWorkerBridge` answers for the engine side. The page writes its options and callbacks in `Module.haylen`, which the engine side only reads, and the page side alone writes the API there that a page uses: the links that open the page, the contexts of the web modules of plugins and the editor contract of the next section. The web modules of plugins add their handlers and send their events through their contexts, as the [platform bridge guide](../platform/platform-bridge.md#web) describes. None of these calls reloads the page.

| Function | Meaning |
| --- | --- |
| `openLink(url)` | Hands the app a link that opened the page, such as a link of a URL scheme of a plugin that the address of the page stands in for. The app hears it as [`linkOpened`](../lua-api/events.md#app-and-plugins), the link that started the page once `source/main.lua` ran, and a link that arrives while an app that the app launched plays ends that app, as on the other platforms. |
| `playAnyway()` | Takes the turn screen away for a person who does not turn the device, as the [orientation guide](../platform/orientation.md#playing-without-turning) describes. Call it inside an input of the person, such as the click of a button, since a browser goes fullscreen only then. |
| `createPluginContext(id, parameters, userActivation)` | The context of the web module of a plugin, with the values of its parameters and the methods that need an input of the person, as the [plugin guide](../platform/plugins.md#web-modules) describes. |
| `nativePlugins()` | Returns the ids of the plugins that have a web module. |

No C++ exception crosses into the page, since every function that the page calls runs through the [guard of the entries](../core/architecture.md#entries-from-other-languages). A function of the runtime that fails while it answers the page throws an `Error` with the reason. Otherwise it logs an engine error that names the function, and the page goes on.

The runtime reports back through callbacks that the page assigns to `Module.haylen`:

| Callback | Arguments |
| --- | --- |
| `onLog(level, message)` | The `level` is `'debug'`, `'info'`, `'warning'` or `'error'`. |
| `onError(error)` | The [error record](#error-records) of the error that stopped the app. An error that stops a start which a request `run` or `loadZip` waits for reaches only the answer of that request, so an editor hears it once. |
| `onStarted(app)` | `{name, identifier, version, build}` from `haylen.json`. |
| `onStopped(stopped)` | `{status}`. The app ended, with the status of [`haylen.quit`](../lua-api/haylen.md#haylenquitoptions), 0 unless the quit named another, or `null` for a worker that `Module.haylen.editor.terminate()` ended, which leaves no status. |
| `onLoadProgress(progress)` | `{loaded, total}` in bytes while the runtime downloads what the app needs before it starts: the WebAssembly module, unless the page instantiates it with `Module.instantiateWasm`, the files that the build preloads, the package of `packageUrl`, the [shaders of 3D of the page](#the-shaders-of-3d-of-a-page) and the content of a [release](../content/content.md#the-web) that the app needs. A page with this callback shows that content itself, so the update screen of the engine stays away until the splash ended or a download failed. A download that starts once every earlier one ended counts from 0 again. The `total` is 0 while the size of a download is unknown, as for a compressed response, which tells only its compressed length. |
| `onSplashEnded(splash)` | `{fadeOut}`, the seconds of the fade out of `haylen.json`. The runtime ended the splash screen, which the page then fades out over those seconds. |
| `onTurnDevice(screen)` | `{turn, orientation}`. A phone or a tablet holds the page in an orientation that the app does not take, the one of `haylen.json` or the last one of `window.lockOrientationAsync`, while the browser keeps the screen from turning, so `turn` is `true` and the page shows its turn screen over the canvas with the `orientation` the app wants, `'landscape'` or `'portrait'`. It is called again with `turn` set to `false` as soon as the device turns or the page calls `playAnyway`. The app runs on under the screen. Desktop browsers never call it, since their windows do not turn. |
| `onReloaded(report)` | In development, after every batch of changes that hot reload applied, the [reload report](#reload-reports). |
| `onLogPoint(hit)` | `{path, line, message}`. A line with a [log point](#debugging-the-app) of the editor contract ran, with the text of its message. |
| `onStats(stats)` | About once per second: `fps`, `frameMilliseconds`, `averageMilliseconds`, `rendering`, `assets`, `voices`, `scopes` and `audio`. The `rendering` holds the counters of the frame composer and of every renderer by name, the same as `rendering` of [`debug.stats`](../lua-api/debug.md#debugstats), such as `drawCalls`, `passes`, `sprites`, `vertices`, `textureSwitches` and `uploadedBytes`. The `scopes` are a list of `{name, milliseconds, calls, depth}` profiler scopes. The `audio` is the output of the app as `{available, state, sampleRate, bufferedMilliseconds, blocks, underruns}`, or only `{available}` while the app runs without an audio output. |

In `onStats`, `available` tells whether the app plays sound, `state` is the state of its `AudioContext` and `bufferedMilliseconds` is the mixed audio that waits ahead of the output. The `blocks` count the blocks mixed so far, and `underruns` the render quanta that the processor played without samples.

Callbacks run in a microtask right after the frame that raised them. So they may call back into the runtime, even to run the app again.

### The editor contract

An editor, such as a playground of a website, edits a project and runs it with `Module.haylen.editor`. The playground runs Lua, JSON and assets against the precompiled engine of the page, so it never compiles C++. The engine parts of plugins reach it as prebuilt side modules, which the [dynamic runtime](#loading-the-engine-parts-of-plugins) loads.

The contract has a version, `Module.haylen.editor.protocol`, which is `6`. A later version that changes a request or a record raises it. Every request goes through one function:

```js
const answer = await Module.haylen.editor.request(method, params);
```

Each request gets an id, which its answer carries as `request`, and a promise. The promise resolves once the request completed, and rejects with an `Error` whose `code` is a stable code and whose message is a sentence for the person. The codes are `invalidRequest`, `invalidPath`, `missingFile`, `projectBudget`, `package` for bytes that are no zipped package, `notEditable` for the runtime of a release, `notRunning` when no app plays, when the package holds no files to run or when a stop ended the app before it answered, `unsupported`, `disposed` for a request that the end of the runtime left without an answer or that came after it, `terminated` for a worker that the editor terminated and `failed` for every other failure, which its message names. A request made before the runtime started waits for it, and fails with `failed` and the reason when the runtime cannot start, such as when its module, its worker script or a web module of the page does not load. That reason reaches `onError` too.

| Request | Params | Answer |
| --- | --- | --- |
| `hello` | | `{protocol, capabilities, storage}` |
| `edit` | `{operations}` | `{revision}` once the package changed |
| `clearFiles` | | `{revision}` once the app stopped and the package is empty |
| `applyChanges` | | `{revision, report}` once the frame that applied the changes ended |
| `run` | | `{revision, app, error}` once the app started |
| `loadZip` | `{bytes}`, an `ArrayBuffer` or a view of one | `{revision, app, error}` once the app of the zipped package started |
| `stop` | | `{revision}` once the app ended |
| `pause`, `resume` | | `{paused}` |
| `console` | `{line}` | `{ok, output}` once the next frame ran the line, which on a paused app comes once it resumed |
| `inspect` | `{path}` | `{path, entries}` once the next frame read them, as for `console` |
| `setLogPoints` | `{path, logPoints}` | `{logPoints}` with `{line, set, reason}` for each one |
| `watchErrors` | `{watch}` | `{watch}` |
| `errorStack` | | `{message, frames}` of the last watched error |
| `scopes` | `{frame}` | `{scopes}` with `{name, reference}` for each one |
| `variables` | `{reference, start, count}` | `{variables}` with `{name, value, type, reference}` for each one |
| `evaluate` | `{expression, frame}` | `{value, type, reference}` |
| `plugins` | `{plugins}` | `{plugins}` once every module of the list started and every engine part loaded |
| `dispose` | | `{disposed}` once the runtime ended |

The `capabilities` say what this runtime offers, each as a boolean: `packageEditing`, which the runtime of a release lacks, `developmentReload` for a page in development, `pause`, `console`, `inspection`, `cancellation` for the [execution budget](../core/lua.md#the-execution-budget) of a page in development, `storageNamespaces`, `debugging`, which is `true` for a page in development without a development server and tells that the requests of [the debugger](#debugging-the-app) work, `workerHosting`, which is `true` when the runtime runs in a dedicated worker, as [hosting the runtime](#hosting-the-runtime) explains, `pluginModules`, which tells that the request `plugins` runs the web modules of plugins, `editorModules`, which tells that it runs their [editor modules](#extending-the-editor) too, and `engineModules`, which is `true` on the dynamic runtime alone and tells that the request [loads their engine parts](#loading-the-engine-parts-of-plugins). The `storage` is `{namespace, available, reason}`: the storage namespace of the page, or `null` for the default database, whether this tab holds its user data, and the sentence that tells why not, or `null`, as [the user data of a tab](#the-user-data-of-a-tab) describes.

#### Editing the package

The request `edit` applies a batch of operations to the package that plays, all of them or none:

- `{op: "write", path, content}` adds or replaces a file, with `content` as a string, which goes as UTF-8, or as bytes, an `ArrayBuffer` or a view of one.
- `{op: "remove", path}` removes a file.
- `{op: "rename", from, to}` moves a file to another path, replacing a file there.

Paths are relative to the root of the package, such as `source/main.lua` or `content/ui/logo.png`. The batch checks every operation before it changes anything. A path that is empty, is absolute or leaves the package fails it with `invalidPath`, and a remove or a rename of a file that the package does not hold at that point of the batch fails it with `missingFile`. A batch after which the package would hold more files or bytes than `Module.haylen.projectBudget` allows fails with `projectBudget` and a sentence that names both counts, and so does a zipped package of `loadZip`, so a project never fills the memory of the page. Every batch that applied makes a new revision of the package, a number that grows by one, which its answer carries. The app reads an edited file the next time it loads it, and `applyChanges` applies the files of every batch since the last `applyChanges` at once.

A page without a release, `packageData` or `packageUrl`, such as a page of the editor before its first project, starts with an empty package and shows the empty screen of a stopped app until the editor runs a project, since a package without files plays no app on any platform and the log says so. The request `clearFiles` stops the app and empties the package, for a project that the editor writes file by file before `run`. The request `loadZip` replaces the package with a zipped one and runs it, and bytes that are no zip archive fail it with `package` and leave the app as it is. A project needs no shaders of 3D of its own: a package without the folder `haylen-shaders` draws with the [shaders of 3D of the page](#the-shaders-of-3d-of-a-page).

#### Applying changes

The request `applyChanges` hands the changed files to the app as one batch at the start of the next frame. Its answer comes once that frame ended and carries the revision that the batch applied. A page in development reloads them the way [hot reload](../core/lua.md#hot-reload) applies saved files, and the `report` is the [reload report](#reload-reports) of the batch, which tells for every file whether it applied in place or restarts the app and why, or `null` when no file changed since the last `applyChanges`. The engine restarts the app itself for a file that needs it, so an editor never restarts it on its own and never guesses from the extension of a file. Any other page restarts the app, and the `report` is `{revision, outcome: "restart", restarted: true, reason, files}` with every file restarting for that reason. A paused app applies no changes, so the answer comes once it resumed, and a request without a playing app fails with `notRunning`, as one does that waits when the app stops. An app that `run` or `loadZip` starts reads every file as the package holds it, so a request that still waited then answers with `null` as its `report`.

A module that fails to reload keeps running the code it had, while the package keeps the new file, so the report rejects the file with its error and the error screen shows it. Nothing rolls the file back. The next batch that fixes the module, or that writes the exact text that the module runs, resumes the app. An error of a lifecycle step, or the execution budget, is no error a reload fixes, so the next batch restarts the app.

#### Running, pausing and stopping

The request `run` starts the package from `source/main.lua`, in place of the running app, with a fresh Lua state, and its answer comes once the app started. The main script ran by then, also when the start of the app waits for a download first, such as the one of the content that the app needs or of the index of the shaders of 3D of the page, so a line of `console` that follows the answer reads the globals of the project. The `app` of the answer is `{name, identifier, version, build}` from `haylen.json`, and its `error` is the [error record](#error-records) of an error that stopped the start, or `null`. That error reaches the editor only there and never through `onError` too. A package whose `haylen.json` is invalid answers with the error and no app. Running again needs no reload of the page, and the audio contexts and the graphics device of the page stay for the next app. A run leaves nothing of the app before it: its voices and their processors end, its timers, tasks and pending work end with its Lua state, and the page keeps one audio context for each sample rate, which the person already unlocked, so the next app plays at once, in WebKit too.

The request `pause` keeps the last frame on screen and the app sees the pause as a suspend, as a hidden page does. A paused app runs no frame and applies no changes until `resume`. A `run` always leaves the app running. The request `stop` ends the app and leaves an empty canvas until the next `run`.

The editor always acts on its own project. While an app that the project started with [`haylen.launch`](../lua-api/haylen.md#haylenlaunchpath-options) plays, `edit` changes the files of the project, and `run`, `loadZip`, `stop` and `clearFiles` end the launched app with it.

#### Running the web parts of plugins

The Lua part of a plugin reaches the app through the package, as `plugins/<id>/plugin.json` and `plugins/<id>/source/`, which `edit` writes like any file. Its web part is the ES module that a built site loads from `haylen-plugins.json`, and the request `plugins` loads it into a page without a reload, before the next `run`. Each item names the `id` of the plugin, its `module`, as an address relative to the page or as the bytes of its source in an `ArrayBuffer` or a view of one, its `parameters` and the names of the methods that need a gesture of the person in `userActivation`:

```js
const source = await (await fetch("plugins/greeter/web/greeter.js")).arrayBuffer();
await editor.request("plugins", { plugins: [{ id: "greeter", module: source, parameters: { greeting: "Hello" } }] });
await editor.request("run");
```

The request stops the web parts that run first, the last that started first, with their `stop(context)`, and then ends what their contexts still hold: the handlers of their methods, their screens, their listeners of the events of the engine, their covers of the app and the elements of their overlays. Then every module imports and every plugin starts in the order of the list with the same [context](../platform/plugins.md) that a built site gives it, so a plugin runs in a playground as it runs in a built app. A list that is not well formed fails with `invalidRequest`, and a module that does not import or a plugin whose `start` fails fails with `failed` after the plugins of the list that started stopped again, so either every plugin of the list runs or none does. An empty list stops every web part. A module from bytes has no address of its own, so it reaches the module of another plugin through the address of that module. In the Worker mode the page answers the request, since the web parts of plugins always run on the page.

#### Extending the editor

A plugin extends the editor through an editor module, an ES module of its folder that the [`web.editorModule` contribution](../platform/plugins.md#the-site-of-a-plugin) names. The site of an app leaves it out, since only an editor runs it. An item of the request `plugins` hands it in `editorModule`, as an address relative to the page or as the bytes of its source. An item needs at least one of `module`, `editorModule` and `engineModule`, the [engine part](#loading-the-engine-parts-of-plugins). The request starts the modules in the order of the list, the web module of each plugin first and then its editor module, and stops them in reverse, as it does for web modules, so either every module of the list runs or none does.

The editor module exports its class as its default export, and the runtime calls its `start(context)` and its optional `stop(context)`. The context holds the `id` and the `parameters` of the plugin and adds the extensions of the editor, each until the connection that its method returns disconnects or the module stops:

| Method | What it adds |
| --- | --- |
| `addInspector(type, create)` | What the editor shows in place of its own list of the properties of an object whose type is `type`, such as `Camera2D`, the `type` of the entries of `inspect`. |
| `addPropertyEditor(type, property, create)` | What the editor shows to edit one property of the objects of a type, such as the `zoom` of `Camera2D`. |
| `addGizmo(type, create)` | The handles that the editor draws over the view of the app for a selected object of a type. |
| `addPanel(name, create, {title})` | A panel of the editor, named `<id>.<name>`. |
| `addCommand(name, run, {title})` | A command of the editor, named `<id>.<name>`, which the editor runs from its menus or its palette. |
| `request(method, params)` | Sends a request of the editor contract, such as `inspect` or `console`, besides `plugins` and `dispose`, which only the editor sends. |

The editor reads the extensions through `Module.haylen.editor.extensions`. Its `list(kind)` answers the extensions of one kind, `inspector`, `propertyEditor`, `gizmo`, `panel` or `command`, in the order they were added, each with its `plugin` and the values that its method took, and `on("changed", listener)` calls the listener once after every change until its connection disconnects. The runtime only keeps the extensions, so the editor decides when it calls `create` and `run` and what it hands them, such as an element of its page and the entries of `inspect` that describe the object, with the group, hint, unit and options that [the types](../core/types.md) give each property. A panel or a command whose name another one of its kind holds fails its method.

```js
// plugins/terrain-kit/web/terrain-editor.js
export default class TerrainEditor {
    start(context) {
        context.addPropertyEditor("Terrain3D", "height", (element, entry) => {
            const slider = document.createElement("input");
            slider.type = "range";
            slider.value = entry.value;
            element.append(slider);
        });
        context.addCommand("flatten", () => context.request("console", { line: "lua terrain:flatten()" }), { title: "Flatten the terrain" });
    }
}
```

```js
const source = await (await fetch("plugins/terrain-kit/web/terrain-editor.js")).arrayBuffer();
await editor.request("plugins", { plugins: [{ id: "terrain-kit", editorModule: source }] });
for (const command of editor.extensions.list("command")) {
    addMenuItem(command.title, () => command.run());
}
```

#### Inspecting the app

The request `inspect` lists the values of the running app at a path of the [inspector](../lua-api/debug.md#inspector), without changing anything: an empty path lists the roots, such as `watched`, `scenes`, `globals` and `worlds3d`, and a path such as `scenes.1` lists the keys of that value. The root [`worlds3d`](../lua-api/debug.md#worlds-of-3d-in-the-inspector) gives an editor the scene of 3D: the tree of the nodes of each world with their components, meshes, materials and lights. Each entry is `{key, type, value, editable, expandable}`, where `value` is the value as short text, `editable` tells whether the inspector edits it and `expandable` tells whether the path of the entry lists more, and a property of a native object adds the `group`, `hint`, `unit` and `options` that its [type](../core/types.md) gives it. The inspector reads tables raw, so it never runs code of the app. A request outside development fails with `unsupported` unless `debug.console` of `haylen.json` turns the console on, and so does one to an app that removed the plugin `haylen.debug`, while a path that leads nowhere fails with `invalidPath`.

#### Debugging the app

The editor debugs the Lua of the app with the [debugger](debugger.md) of the engine, by the same rules as an editor that attaches to `haylen app run`. A page cannot halt, as [the debugger guide](debugger.md#the-web) explains, so these requests never stop the app. They work while the app runs and while it is paused, and each one is handled between two frames.

The request `setLogPoints` replaces the log points of one file. Each log point is `{line, message, condition, hitCount}`. The `message` is the text that the page hears through `onLogPoint` when the line runs, where each Lua expression between braces turns into its value. The optional `condition` is a Lua expression that must be true, and the optional `hitCount` counts the hits, such as `5` or `">= 5"`, as [a breakpoint](debugger.md#breakpoints) does. The answer says for each log point whether it is `set`, or the `reason` why not, and an empty list removes them all. The log points stay for every app that runs after them, so an editor sets them before the first `run` too, and sends them again when lines move in the file.

The request `watchErrors` turns on or off that the debugger keeps the stack of an error that no `pcall` or `xpcall` of the app catches. It is off until the editor asks for it, since a watched app reports every call of a function to the debugger and runs slower. The debugger keeps the last error alone, with its 100 innermost frames, its locals and its upvalues, and the values of that error stay in memory until the next one, the next app or the end of the watch. Then these requests look at it:

- The request `errorStack` answers the `message` of the error and its `frames`, the innermost first, each `{frame, function, path, line}`. A native frame has an empty `path`. The request fails with `failed` while no watched error left a stack.
- The request `scopes` answers the scopes of a `frame`: `locals`, `upvalues` and `globals`, each with a `reference`.
- The request `variables` lists the values of a `reference`, from the place `start` and at most `count` of them, or all of them without the two. Each value is short text with its `type` and a `reference` of its own, which is 0 for a value that holds nothing more. The debugger reads every value raw, so looking never runs code of the app.

The request `evaluate` runs a Lua expression or statement. With a `frame` of `errorStack` it sees the locals of that frame, and without one it sees the globals of the app. An evaluation runs under the [limit of the debugger](debugger.md#values-and-evaluations), so one that lasts longer than a second fails and the page goes on. The `reference` of its value opens with `variables` until the next evaluation. An evaluation is code of the person, so it can change the app.

A request with a wrong param fails with `invalidRequest`, and one that the debugger turns down, such as an evaluation that raises an error or a `reference` that is gone, fails with `failed` and the reason. Outside development, for a C++ app without Lua and on a page that `haylen app run` serves, whose debugger belongs to the editor that attaches to its port, every one of them fails with `unsupported`.

```js
Module.haylen.onLogPoint = (hit) => console.log(hit.path + ":" + hit.line + " " + hit.message);

async function watch() {
    const logPoints = [{ line: 12, message: "Hit {target.name} for {damage}", condition: "damage > 10" }];
    await editor.request("setLogPoints", { path: "source/combat.lua", logPoints });
    await editor.request("watchErrors", { watch: true });
}

async function showLastError() {
    const { message, frames } = await editor.request("errorStack");
    console.log(message);

    const { scopes } = await editor.request("scopes", { frame: frames[0].frame });
    const locals = scopes.find((scope) => scope.name === "locals");
    const { variables } = await editor.request("variables", { reference: locals.reference });
    for (const variable of variables) {
        console.log(variable.name + " = " + variable.value);
    }
}
```

#### Ending the runtime

The request `dispose` ends the runtime for good: the app stops, the player ends with its window and its graphics device, the web parts of the plugins stop with their `stop(context)`, the last plugin first, every audio context and its processors close, and the user data reaches its database. The document is then the site's again: the runtime listens to nothing of the page any more, its hidden text fields, its overlay and its other elements leave the document, the pointer, the screen and the orientation are free, a fullscreen that the app entered ends and the turn screen goes. The browser also gets the graphics back at once, the device of WebGPU and the context of WebGL2, of which Chrome keeps 16 in a page before it takes the oldest one away, so the canvas shows nothing any more. Its answer comes once all of that ended, so the page can then remove the frame that hosts the runtime, which also gives back the memory of the runtime. A document runs one runtime, since the scripts of the runtime load once in it, so a site that plays one project after another gives each runtime a frame of its own or loads its page again. A browser that refuses to write the user data fails the request with `failed` and its reason, after the runtime ended all the same. Every later request fails with `disposed`.

#### Loading the engine parts of plugins

The engine part of a plugin is C or C++ that a built app links in. A web editor never compiles, so it runs a second player, the dynamic runtime, which loads the engine parts of plugins as side modules of the dynamic linking of Emscripten. Only a web editor needs it and it compiles the engine a second time, so the web SDK holds it only once [`haylen sdk build`](../reference/commands.md#sdk-build) with `--dynamic-runtime` built it, as a slice of its own, `web-wasm32-dynamic`, whose `linkage` is `dynamic` and which no app build takes. Its `player` folder holds the files of the web player. The command [`haylen plugin package`](../reference/commands.md#plugin-package) with `--target web` builds the side module of each plugin, `libhaylen-plugin-<id>.so`, next to its static library, and stops with the command to run when the SDK holds no dynamic runtime. The page names the side modules in `Module.haylen.pluginLibraries`, and the runtime downloads and compiles them before the app starts, writes them to `/haylen-plugins` with a list of them and starts the engine with that list, as the desktop player does with `--plugins`. Every engine of the page then adds those plugins after the built-ins.

```js
Module.haylen.pluginLibraries = [
    {id: 'camera-scanner', url: 'plugins/libhaylen-plugin-camera-scanner.so', entry: 'haylen_plugin_camera_scanner'},
];
```

```sh
haylen sdk build --target web --dynamic-runtime
haylen plugin package plugins/camera-scanner --target web --output ../camera-scanner-release
```

An editor gives a project its engine parts through the request `plugins`, without a reload of the page. An item names the side module of the plugin in `engineModule`, as an address relative to the page or as its bytes in an `ArrayBuffer` or a view of one, next to the `parameters` of the plugin:

```js
const { capabilities } = await editor.request("hello");
if (capabilities.engineModules) {
    await editor.request("plugins", { plugins: [{ id: "camera-scanner", engineModule: "plugins/libhaylen-plugin-camera-scanner.so", parameters: { quality: "high" } }] });
    await editor.request("run");
}
```

- The next `run` or `loadZip` starts the app with the engine parts of the list. The app that plays keeps its own until then.
- Every request replaces the engine parts of the list before it, and those of the engine scope that `Module.haylen.pluginLibraries` named. An empty list leaves the engine with its built-in plugins alone.
- A plugin of the process scope starts with the page, before any request, so only `Module.haylen.pluginLibraries` loads it, by its `processEntry`.
- A side module that cannot load, such as one that another version of Haylen built, fails the request with `failed`, and then no module of the list runs. The runtime of the web player, which links its plugins in, fails it with `unsupported`.
- WebAssembly never unloads a module. The same bytes of a plugin load once, while every changed version of its side module stays in the memory of the page until the page reloads.

An app that a developer publishes never takes this runtime. Its build links the engine parts of its plugins into a runtime of its own. The [plugin library check](testing.md#the-plugin-library-check-of-the-web) loads an engine part both ways and measures the size and the start of the dynamic runtime next to the runtime of the web player.

The engine port compiles the dynamic runtime in a tree of its own, `web-dynamic-<configuration>`, whose objects are all position-independent code, as a main module needs. It builds the libraries of the tree first and writes the list of what they take from the C and C++ libraries of Emscripten, `haylen-dynamic-exports.txt`, which the link of the player exports to side modules. The mathematics, the memory, the strings, the kinds of characters, the numbers in texts, the sorting and the formatting of the C library and the whole C++ library join the list whether or not the engine calls them, so a part and the libraries that it links find them. Emscripten [keeps its system libraries in the one main module](https://emscripten.org/docs/compiling/Dynamic-Linking.html) and links none into a side module, so a plugin carries no copy of them. That link optimizes for `-O2`, like the link of a side module, since from `-O3` on Emscripten drops the exports that nothing in the page calls, the stack pointer and `malloc` among them, and then no side module loads. A side module reaches the engine through the tables of the [plugin contract](contract.md) alone, so those functions are all it imports. The slice keeps the names that the linked player really offers in `share/haylen` as its file `exports`, where `plugin package` refuses a side module that needs anything else and names each function. A side module runs only on the version of the plugin contract that built it, like every prebuilt binary, as [prebuilt engine parts](distribution.md#prebuilt-engine-parts) describe.

### Error records

Every error that stops an app reaches the page as one record, through `onError` or, for a start that a request `run` or `loadZip` waits for, through the answer of the request. The reload reports carry the same records:

| Field | Meaning |
| --- | --- |
| `code` | What kind of error it is: `syntax` for a Lua file that does not compile, `runtime` for code that raised an error, `package` for a package that cannot open or whose `haylen.json` is invalid, `asset` for an asset that could not load, `executionBudget` for code that ran longer than the [execution budget](../core/lua.md#the-execution-budget), and `memory` for an app that ran out of memory, of its memory budget in development or of the system. |
| `phase` | Where the app stood: `startup` while it starts, from its plugins to `source/main.lua`, `lifecycle` in a step of its lifecycle, such as a scene `enter`, `frame` in code of a frame, such as an update, a timer or a listener, `reload` in a reload of development, and `graphics` once every graphics API of the page failed, after which the app cannot draw, not even its error screen. The splash of the engine comes back for that one with the reason and its button. |
| `message` | The sentence for the person, without the position in front of it. |
| `file`, `line` | The project-relative path of the file, such as `source/player.lua`, and the line, or an empty `file` and line 0 when no script position is known. Lua tells lines only, so a record has no column. |
| `callback` | For an error of the execution budget, the step of the engine that ran too long, such as `start`, `update`, `fixedUpdate`, `render`, `scripts` for the callbacks of promises and tasks, `event` or `reload`. |
| `traceback` | The stack as text, one frame per line. |
| `frames` | The same frames as `{source, line, function, kind}` objects, innermost first, with the kind `script`, `native` or `main`. |

The machine fields never change with the language of the person, while `message` and `traceback` are text for the person.

### Reload reports

A report of hot reload is `{revision, outcome, restarted: false, files, modules, restored, assets, rejected, resumed, milliseconds}`. The `revision` is the revision of the package that the batch brought the app to: the number of the batch of the development server, of the edits of the page or of the scan of the package folder, the newest of them when one frame takes several. The `outcome` tells what the batch did as a whole:

| Outcome | Meaning |
| --- | --- |
| `applied` | Every file that the batch read applied in place. |
| `unchanged` | No file changed what runs, such as files that the next load reads or that hot reload never reads. |
| `rejected` | Every file that the batch read was rejected, so the app runs as before. |
| `partial` | Some files applied in place while others were rejected, or a `reloaded` hook raised an error after the modules applied, so the app runs part of the revision until a fix is saved. |
| `restart` | The app restarts for a file of the batch, which applies every file of it. |

The `files` hold one `{path, change, reason}` for every file of the batch, whose `change` says what the batch did with it and whose `reason` is the sentence that tells why:

| Change | Meaning |
| --- | --- |
| `inPlace` | The file applied while the app runs on with its state: a module that reloaded, a module whose file holds again the code that runs, a removed module that no code requires, which left the app, or an asset that uses the file and changed in place, such as a texture, a shader, JSON, a font, a sound or a model whose image changed. |
| `nextLoad` | Nothing of the app uses the file now, such as a Lua file that no module loaded yet or an asset that nothing holds, or an earlier file of the same batch already changed every asset that uses it, or assets of a type that cannot change in place use it, which announced `assetChanged`. The next load reads it. |
| `ignored` | Hot reload never reads the file, such as a hidden file, a backup file or a file under `source/` that is not Lua. |
| `rejected` | The file could not apply, and `rejected` holds its error record. |
| `restart` | The app restarts for the file, such as for `haylen.json`, `source/main.lua`, a plugin manifest, a removed module that code of the app requires or a module that cannot change in place, or the restart that another file asked for applies it too. |

The `modules` and `assets` are the files that reloaded in place, the `restored` are modules whose file holds again the code that runs after a reload of them failed, and the `rejected` are `{path, error}` for every file that could not apply, with its [error record](#error-records). The `resumed` tells whether the app left the error screen. Right before a restart the report is `{revision, outcome: "restart", restarted: true, reason, files}`, whose `reason` is the reason of the restart. The request `applyChanges` answers with the report of a revision at or past its own, never with the report of an earlier one.

```js
const editor = Module.haylen.editor;
Module.haylen.onError = (error) => console.error(error.code + " " + error.file + ":" + error.line + " " + error.message);

async function play(files) {
    await editor.request("clearFiles");
    const operations = Object.entries(files).map(([path, content]) => ({ op: "write", path, content }));
    const { revision } = await editor.request("edit", { operations });
    const started = await editor.request("run");
    if (started.error) {
        console.error(started.error.file + ":" + started.error.line + " " + started.error.message);
        return;
    }
    console.log("Revision " + revision + " runs " + started.app.name);
}

async function save(path, content) {
    await editor.request("edit", { operations: [{ op: "write", path, content }] });
    const { report } = await editor.request("applyChanges");
    for (const file of report.files) {
        console.log(file.path + " " + file.change + ": " + file.reason);
    }
    return report.restarted ? [] : report.rejected;
}
```

### Hosting the runtime

One runtime plays one app at a time, and a page holds one runtime, since the runtime keeps its state in the global `Module` of the page. Two players coexist only in two frames or windows of their own, each with its own runtime. A project of the editor whose `haylen.json` names no `identifier` takes the identifier of the origin of the page and its `storageNamespace`, such as `https://editor.example.com/project-42`, by the rule of the [identifier](distribution.md#identifier), so two projects of a site never share an identifier and the identifier and the database of the user data belong to the same project. A page that names `Module.haylen.storageNamespace` before the runtime loads, such as `project-42`, keeps the user data of its apps in the IndexedDB database `/persistent/project-42`, apart from every other namespace and from pages without one, and the editor deletes the data of a project with `indexedDB.deleteDatabase("/persistent/project-42")` while no runtime uses it. A namespace is 1 to 255 letters, digits, dots, dashes and underscores, and it starts with a letter or a digit.

#### The user data of a tab

Two tabs that wrote one database would overwrite each other's changes without a word, since each keeps a copy of the files in its memory and writes the whole copy back. So one tab of the site holds a database at a time. Before the app starts, the runtime asks the browser for the lock of its database through the Web Locks API of the browser, `navigator.locks`, named after its folder, such as `haylen-user-data:/persistent/project-42`, and holds it until the runtime ends with `dispose` or `terminate()` or the page goes away. A page whose lock another tab holds still runs its apps, but keeps no user data: [`haylen.storage`](../lua-api/storage.md#a-tab-without-its-user-data) holds no file there, and every write, save slots and preferences included, fails with the code `unavailable` and the sentence `Another tab of this site uses the storage namespace "project-42", so this page keeps no user data. Close the other tab and load this page again.`, the log of the page warns with it, and `hello` answers `storage.available` as `false` with that sentence as `storage.reason`. So an editor tells the person instead of letting two tabs diverge. The browser gives the Web Locks API only to secure pages, those of `https` and of `localhost`, so a page without it warns in its log that it cannot tell whether another tab writes the same user data, and keeps its user data as before. The user data and each app group load and save on their own, so a database that fails leaves the others as they are. A database that fails, to load or to save, gets one more try over a new connection, since a browser may lose the connection of a page that was in the background. One that still does not load leaves the app without its user data the same way, with the reason of the browser in its sentence, so a save never writes over data that the page could not read.

An editor that must keep answering whatever the code of a project does runs the runtime in the Worker mode, in a dedicated worker that it ends when the code of a project stops answering. A page asks for the Worker mode with `Module.haylen.hosting = "worker"` and loads `haylen-page.js`, the page side of the runtime, instead of the runtime script:

```html
<canvas id="canvas"></canvas>
<script>
    var Module = {
        canvas: document.getElementById("canvas"),
        haylen: { hosting: "worker", runtimeUrl: "player/haylen.js", development: true, storageNamespace: "project-42" },
    };
</script>
<script src="player/haylen-page.js"></script>
```

Like a page that holds the module, a page of the Worker mode runs the functions of `Module.preRun` first and holds the start until every `Module.addRunDependency` was released with `Module.removeRunDependency`, and it hands the worker the compiled module of `Module.haylen.wasmModule` when it downloaded the module itself. The bytes of `Module.haylen.packageData` move to the worker without a copy, so the page holds neither once the worker started. The page side reads the device, starts `haylen-worker.js` next to the runtime script as a dedicated worker and hands it the canvas as an `OffscreenCanvas` with the options of the page. The worker loads the runtime script, whose engine side draws into the canvas through WebGPU or WebGL2 and runs the frames on the animation frames of the worker, through the worker layer of `engine/src/runtime/worker/`. The two sides talk through messages:

- The page posts the input over the canvas: the keys that reach the app by their `code`, the mouse and the pens and fingers of pointer events, the scrolls and the focus of the page, and the controllers of the Gamepad API in its standard mapping at every animation frame of the page.
- The page posts the state that the engine reads during a frame whenever it changes: the size of the canvas box and the pixels of the screen in each CSS pixel, the safe area, the fold, the orientation, fullscreen, the text of the clipboard, the screens and the plugins with a web module.
- The page posts the requests of the editor, which the worker answers with the contract of the runtime on the page, and the calls of its page side into the engine, such as the answers of plugins and the edits of text fields. What the page posts before the worker started waits for it.
- The worker asks the page to follow each report of the system, the network, the time zone, the theme, the languages, the accessibility settings and the battery, as the engine starts to observe it, which happens before the runtime of the worker runs, and to stop when the process ends. The page posts each report back as a call into the engine, which the worker makes once its runtime runs, while the engine reads the languages from the state of the page as it starts, so the first app knows them.
- The worker posts the calls of the engine into the page, such as the text fields to edit, the tree of screen readers, fullscreen, the locks, the clipboard, the cursor, the title and the calls of the platform bridge, and a heartbeat four times a second while it answers.
- Audio, videos and outputs stay on the page. The page owns the audio context of each output and hands its processor one end of a `MessageChannel` and the worker the other, so the mixer of the worker posts its blocks straight to the processor. A video plays in an element of the page, which posts each new picture to the worker as an `ImageBitmap` with its sound, and an output on another screen opens a window of the page whose canvas the worker draws into as another `OffscreenCanvas`.

Everything else stays in the worker: the user data in IndexedDB, the WebSockets of the app, the downloads and the content store. In the Worker mode `hello` reports `workerHosting` as `true`, and the editor gains two functions:

| Function | Meaning |
| --- | --- |
| `Module.haylen.editor.heartbeat()` | The milliseconds since the worker last answered, which grow while code of the app holds the worker, such as code whose [execution budget](../core/lua.md#the-execution-budget) has not run out yet, code outside development, which has no budget, or a native function that runs long. |
| `Module.haylen.editor.terminate()` | Ends the worker at once, rejects every request that waits with the code `terminated` and releases what the page holds for the runtime: the web parts of the plugins, which stop with their `stop(context)`, its audio contexts, text fields, videos, outputs, native views, the elements of screen readers, locks and every listener, as [ending the runtime](#ending-the-runtime) describes. Once the audio contexts closed, it calls `onStopped` with the `status` `null` and resolves, and the site then loads the page or the frame again for the next project. |

A `dispose` ends the worker too, once the user data reached its database. The Worker mode has limits that come from the browser:

- The memory of the module stays in the worker, so a `VarnDataView` of the app never reaches the web module of a plugin, which runs on the page, and a call or a screen that carries one fails with the code `unsupported`. A plugin moves bytes instead, which cross as copies. The page could see the memory only if the module kept it in a `SharedArrayBuffer`, which needs a build with shared memory and a page that is cross-origin isolated, and the web build keeps its memory to itself, as it runs on one thread.
- The page cannot answer during a frame of the worker, so an audio output opens before the page knows whether the browser gives it a context. A context or a processor that the browser refuses reaches the engine as soon as the page knows, through `haylen_web_audio_failed`, and the app runs without sound, with the reason in its log and `audio.outputState()` at `unavailable`, as on the page. The `push` of the audio stream of a plugin returns the frames that fit in the room that the worker reported last.
- A browser opens popups, fullscreen, the pointer lock and the windows of outputs only shortly after an input of the person, so the request of the app reaches the page while that input still counts.
- The worker needs the animation frames of workers and the `OffscreenCanvas` of WebGPU or WebGL2. Chrome offers both, as do Firefox 105 and Safari 17 and later. A browser without the animation frames of workers reports the reason to `onError` instead of starting.

A runtime on the page, or in a frame of the same origin, shares the thread of the editor, so code of the app that holds that thread freezes the editor too. In development the [execution budget](../core/lua.md#the-execution-budget) stops Lua code that runs longer than `lua.executionBudget`, finalizers included, and the [bounds of native work](../core/lua.md#native-work-and-its-bounds) keep a native function of the engine from running away. Those bounds stop the app, but only after its time ran out, and nothing bounds code outside development. So an editor that needs isolation uses the Worker mode, whose worker runs on a thread of its own in every browser and which `terminate()` ends at once. A frame of another site, such as a sandbox on a domain of its own, also runs in a process of its own in the browsers that isolate sites, Chromium and Firefox, but not in every browser, and the editor then talks to it with `postMessage`.

## Android

The engine port `android` builds the engine of every ABI with the pinned NDK and Ninja, one ABI after the other in `build/engine/android-<abi>-<config>`, and publishes the Android libraries of Haylen from the Gradle project `engine/platform/android` into the Maven repository of the SDK, as the [distribution guide](distribution.md) describes:

```sh
haylen sdk build --target android
haylen sdk build --target android --architecture arm64-v8a --config Debug
```

Every Android build uses the pinned NDK, `ndk/30.0.16248370` inside the SDK that `ANDROID_HOME` or `ANDROID_SDK_ROOT` names, with `ANDROID_PLATFORM=android-27`, the static C++ library and `ANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES`. This holds even when the environment names another NDK, because the engine and its dependencies build against its headers.

The Android backend builds the apps against this SDK, as [the Android project](distribution.md#the-android-project) describes.

## Apple platforms

The engine port `apple` builds one slice of `Haylen.xcframework` and `HaylenLua.xcframework` per system and environment, each architecture in its own tree `build/engine/apple-<slice>-<architecture>-<config>`, joined with `lipo`:

```sh
haylen sdk build --target ios --target ios-simulator
haylen sdk build --target macos --target catalyst --architecture arm64 --architecture x86_64
```

Slices of the same engine sources and configuration stay in the frameworks, so building the slices of another family later adds them. The Apple backend builds the apps against these frameworks, as [the Apple project](distribution.md#the-apple-project) describes. To debug the engine itself in Xcode, configure the tree of this Mac with `haylen engine configure --xcode`.
