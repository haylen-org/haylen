# 🎮 Ports

This guide explains how someone with access to the SDK of a platform that the repository does not hold, such as a game console, adds that platform to Haylen. It covers the three layers that a console needs, what the repository can and cannot hold, the folder of a port and its `port.cmake`, the SDK of a port, the engine port and the backend that the tooling installs from outside the repository, the platform runtime, the GPU device with its graphics API and shader language, the shader tools, testing, continuous integration, a port step by step and the parts that every port implements.

## Three layers

A console reaches Haylen through three layers, and each one lives where its license allows:

| Layer | What it holds | Where it lives |
| --- | --- | --- |
| The engine | Only what is general to every platform: the player, the renderers, the Lua API, the contracts of windows, services and GPU devices, the mechanism of ports and the plugin contract. | This repository. |
| The console port | The runtime, the window, the GPU device, the audio output, the files and the packaging of the console, with its engine port and its backend for the tooling. | A private repository. |
| The console plugin | The services that only the console offers to games: users and sign-in, achievements, the store, saves of each user, the storage quota, the setup of controllers and their glyphs, with a C++ API and a Lua API. | A private repository. |

The engine never holds a piece of one console, so a console plugs in without a rewrite of the engine. The console plugin is a native plugin like any other, with its `plugin.json`, its Lua API and its native part, as the [plugin guide](plugins.md) describes, and the backend of the port reads its contributions for the platform of the console. This repository only documents the two private layers.

## What a port is

A port is a folder outside the repository that adds a platform to the engine. The cache path `HAYLEN_PORT_DIR` of the engine names it, and the engine then builds for the platform of the port instead of the platform of the toolchain. The port brings two things to the engine, and the engine stays as it is:

- **A platform runtime**: a window and the services of the platform, with the entry point of the process. It takes the place of the [SDL platform layer and the Android runtime](../core/architecture.md#layers).
- **A GPU device**, when the graphics API of the platform is not one of the engine. The device implements the [render hardware interface](../graphics/rhi.md) and draws through the graphics API `port` with the shader language `port`. A platform whose graphics API the engine already has names that API instead.

Everything above those layers, the player, the engine, the renderers and the whole Lua API, is the same as on every other platform. An app runs on a port without a change, and a script sees the port only through [`haylen.platform`](../lua-api/haylen.md#haylenplatform), which names its platform, and [`haylen.graphicsApi`](../lua-api/haylen.md#haylengraphicsapi), which is `'port'` on the device of a port.

The tooling reaches a port through two more pieces, which a Python package of the port installs: an engine port, which builds the SDK of the platform, and a backend, which builds apps against that SDK. [The tooling of a port](#the-tooling-of-a-port) describes them.

## What the repository holds

The SDKs of game consoles, their headers, their graphics APIs, their shader compilers and their documentation come under licenses that keep them private. So the code that calls them never enters this repository, which is public under the MIT License. The repository holds only what every port builds on:

| In the repository | In the private repository of the port |
| --- | --- |
| The mechanism of ports: `HAYLEN_PORT_DIR`, `haylen_port`, the public API of ports in `haylen/port`, the reserved values `Api::Port`, `Language::Port`, `SurfaceKind::Port` and `SystemClient::Os::Port`, and the `port` targets of shader packages. | The `port.cmake` of the port. |
| The contracts of the tooling: `EnginePort`, `PlatformBackend`, the entry point groups `haylen.engine_ports` and `haylen.backends`, and the SDK manifest. | The engine port and the backend of the console, in a Python package. |
| The engine, the player, the renderers, the Lua API and the devices of the public graphics APIs. | The runtime, the window and the services of the console. |
| The test port in `engine/tests/data/port`, which checks the mechanism on a desktop. | The GPU device of the console, its shader tool and its tests. |
| The plugin contract, with its C++ and Lua APIs. | The console plugin. |
| This guide, which names no console and no private SDK. | The build scripts, the private runners of continuous integration and everything else the license of the SDK covers. |

A port never patches the engine in its private repository to work around a missing piece. When a port needs something the mechanism lacks, the mechanism gains it here, in public terms, and every port profits.

## The folder of a port

The folder holds a `port.cmake`, which describes the port with one call of `haylen_port`, and the sources it names. The engine includes `port.cmake` before it picks its platform, so the description decides the platform, the runtime and the devices of the build.

```cmake
haylen_port(
  CONTRACT 76
  PLATFORM console
  SYSTEM_API posix
  THREADS ON
  CAPABILITIES dynamicLibraries
  VARN_DRIVERS SOCKET=EXTERNAL HTTP_CLIENT=EXTERNAL FS=STD
  VARN_DRIVER_SOURCES
    "SOCKET=${CMAKE_CURRENT_LIST_DIR}/varn/ConsoleSockets.cpp"
    "HTTP_CLIENT=${CMAKE_CURRENT_LIST_DIR}/varn/ConsoleHttpClient.cpp"
  RUNTIME_SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/runtime/ConsoleHost.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/runtime/ConsoleRuntime.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/runtime/ConsoleServices.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/runtime/ConsoleWindow.cpp"
  RUNTIME_LIBRARIES console-sdk::system
  DEVICE_SOURCES "${CMAKE_CURRENT_LIST_DIR}/gpu/Device.cpp"
  DEVICE_LIBRARIES console-sdk::graphics
  SHADER_LANGUAGES spirv
  SHADER_COMMAND "${CMAKE_CURRENT_LIST_DIR}/tools/port-shaders" --sdk "$ENV{CONSOLE_SDK}"
  HOST_TOOLS "${CMAKE_CURRENT_LIST_DIR}/tools/port-shaders"
  APP_FUNCTION console_add_app
  APP_MODULE "${CMAKE_CURRENT_LIST_DIR}/cmake/console-app.cmake"
  RELEASE_PROFILE console
  PLUGIN_PART console
  SDK ON
)
```

| Argument | What it gives |
| --- | --- |
| `CONTRACT` | The version of the contract of ports that the port follows. It must be `port::Contract::kVersion` of the [public API of ports](#the-public-api-of-ports), which `engine/cmake/haylen-port.cmake` reads into `HAYLEN_PORT_CONTRACT_VERSION` and which grows whenever that API or `haylen_port` change in a way that a port must follow, so a port of an older contract stops with a sentence that names both versions. |
| `PLATFORM` | The name of the platform in lowercase dash-case, which `HAYLEN_PLATFORM` takes and the services of the port report. It cannot be the name of a platform of the engine. |
| `SYSTEM_API` | The interfaces of the system that the engine compiles its system code against, `posix` or `windows`: the files of the content store with their flush to the disk, the local time, the handlers of native crashes and, with `dynamicLibraries`, the loader of native libraries. The portable code of the engine never asks which system it compiles for, so these are the only parts that a port takes from a system, and everything else of its platform comes through the public API of ports. |
| `THREADS` | `ON` by default, so the worker pools of Varn run the jobs of the engine, its physics steps and the opening of its audio output on threads of their own, whatever the event loop. `OFF` when the platform runs no thread besides the one that plays the frames, so all of that runs on that thread, which needs the event loop `PUMP`. |
| `CAPABILITIES` | What the platform allows apps to do, any of `dynamicLibraries`, which loads libraries at run time, `executableMemory`, which writes code into memory, and `processes`, which starts other processes. The engine answers each one the platform lacks where an app reaches it: without `dynamicLibraries`, `native.load` finds only the libraries linked into the app, which the backend links statically and adds by their names, without `processes`, `io.popen` and `os.execute` fail with a sentence that says so, and `port::Contract::allows` tells native code. Without `executableMemory`, neither `haylen.native` nor the module `ffi` of Varn, which the engine builds with `VARN_FFI_CLOSURES` off, makes a callback that native code calls, since their closures write code into memory, and both fail with the same sentence. Without `processes` the module `process` of Varn takes its driver that runs nothing. The SDK of the port records the capabilities, and the registry of the tooling checks them against what the backend of a target needs. |
| `VARN_DRIVERS` | The drivers of the Lua runtime Varn that the platform takes, as `<NAME>=<DRIVER>` for `EVENT_LOOP`, `SOCKET`, `HTTP_CLIENT`, `HTTP_SERVER`, `CRYPTO`, `PROCESS`, `FFI`, `FS`, `LOG`, `JSON` and `XML`, and `TLS=ON` for TLS. The engine builds the target `port` of Varn, whose every driver that the port does not name is the one that needs nothing of the system, such as no sockets, the portable crypto and the event loop `PUMP`, which [the event loop of a port](#the-event-loop-of-a-port) describes. `EVENT_LOOP=LIBUV` takes the loop of libuv, which needs `THREADS ON` and a toolchain that builds libuv. The WebSockets of the engine, which the development server reaches apps through, run on the event loop with the socket driver of Varn and its TLS, which `TLS=ON` builds, unless the port provides `haylen.platform.WebSockets`, so a platform without a socket driver or that service opens none. |
| `VARN_DRIVER_SOURCES` | The sources of each driver `EXTERNAL` of `VARN_DRIVERS`, as `<NAME>=<path>`, which implement the public header of the module of Varn that every driver of it implements, such as `varn/socket/SocketTransport.h`, so a port brings the sockets, the HTTP transport, the crypto, the processes, the native calls or the files of its system. A transport that completes work through a callback of the system while the loop is pumped counts it in `varn::runtime::HostWork`. |
| `RUNTIME_SOURCES` | The sources of the runtime of the platform, which `haylen-runtime` compiles instead of the SDL platform layer, the Android runtime and the services of the engine. |
| `RUNTIME_LIBRARIES` | The libraries that the runtime links, such as the targets of the SDK. |
| `GRAPHICS_APIS` | The graphics APIs of the engine whose devices the port compiles, by their names in `core::EnumNames<gpu::Api>`, such as `openGl`. |
| `DEVICE_SOURCES` | The sources of the device of the API `port`, which `haylen-gpu` compiles. They define `port::Device::create`. |
| `DEVICE_LIBRARIES` | The libraries that the device links. |
| `SHADER_LANGUAGES` | The languages of `haylen-shaderc` that the shader tool of the port reads, such as `spirv` or `hlsl5`. The shader packages of the engine carry them. |
| `SHADER_COMMAND` | The shader tool of the port, which the shader compiler runs on every stage of the first language of `SHADER_LANGUAGES`, with the file of the code of the stage and the file to write after its last argument. The compiler writes what it wrote into the `port` target of the package. |
| `HOST_TOOLS` | The programs of the port that run on the build machine, such as its shader tool, which the SDK of the port installs in `bin/`. |
| `APP_FUNCTION` | The CMake function that [`haylen_add_app`](../tools/embedding.md) calls to build an app of the platform, instead of the branches of the platforms of the engine. It receives the target, `SOURCES` with the sources of the app and its bootstrap, `LIBRARIES` with `haylen::runtime` and, for a Lua app, `haylen::player`, `CONTENT` with the folder that the app ships, and `RELEASE` when that folder is a protected release. |
| `APP_MODULE` | The CMake file that defines `APP_FUNCTION`, which the engine includes and the SDK of the port installs. |
| `RELEASE_PROFILE` | The content profile of the protected releases of the platform, in lowercase dash-case, which the targets of the backend of the port name so the tooling builds their releases for it. |
| `PLUGIN_PART` | The name of the platform of the port in the `platforms` of plugins and of their contributions, in lowercase dash-case. |
| `SDK` | `ON` when the port builds and installs the SDK of its platform with `HAYLEN_BUILD_SDK`, which stops with a clear sentence otherwise. |

The portable code of the engine never asks which system it compiles for, so the platform folders of the repository stay out of the build of a port even where the compiler of the port targets their system, and `haylen-gpu` compiles with `HAYLEN_GPU_PORT` when the port has a device. A port needs `CONTRACT`, `SYSTEM_API`, `RUNTIME_SOURCES` and at least one graphics API: its own device, the devices of the engine it names, or both. A port with a device of its own needs `SHADER_LANGUAGES` and `SHADER_COMMAND`, and an `APP_FUNCTION` needs its `APP_MODULE`. The configuration stops with a clear sentence when one is missing, when a capability or a host tool is unknown, and when a port without an `APP_FUNCTION` builds an app.

Build the engine with the port through CMake:

```sh
cmake -S path/to/haylen -B build/console -DHAYLEN_PORT_DIR=path/to/haylen-console -DCMAKE_TOOLCHAIN_FILE=path/to/console.toolchain.cmake -DHAYLEN_BUILD_TESTS=OFF
cmake --build build/console --target haylen
```

### The event loop of a port

Varn runs the promises, timers and callbacks of an app on its event loop. The engine polls that loop once per frame within a budget, so the loop never waits on the system inside a frame, and every port drives it from its own run loop through the `frame` of `haylen.core.Embedding`. A port gets the `PUMP` loop by default, which needs nothing of the system: the frames pump it, and the network drivers of the port are external drivers that complete their work through `varn::runtime::HostWork` or post it to the loop. The event loop and the threads are independent. With `THREADS ON`, the worker pools of Varn run the jobs of the engine on threads of their own, and a worker that finishes a job hands what follows to the loop, which the next frame runs. With `THREADS OFF`, the frames run the jobs inside the pump, as on the web. So no port needs an event loop of its own, and a console with threads runs the jobs, the physics and the opening of the audio output off the thread of the frames like any other platform.

### The SDK of a port

A port with `SDK ON` installs the SDK of its platform like any other platform, with `-DHAYLEN_BUILD_SDK=ON` and `cmake --install <build> --component haylen-sdk`. The SDK records the port in `share/haylen/haylen-port.json`, installs its host tools in `bin/` and its `APP_MODULE` in `share/haylen/cmake/port/`, and its package config sets `HAYLEN_PORT_PLATFORM`, `HAYLEN_PORT_CAPABILITIES` and `HAYLEN_PORT_APP_FUNCTION` and includes the module, so `haylen_add_app` builds the apps of the port from the SDK alone.

```json
{
  "platform": "console",
  "contract": 76,
  "capabilities": ["dynamicLibraries"],
  "hostTools": ["port-shaders"],
  "appFunction": "console_add_app",
  "releaseProfile": "console",
  "pluginPart": "console",
  "shaderLanguages": ["spirv"]
}
```

The engine port of the console reads that file into `haylen-sdk.json`, the manifest that every SDK of Haylen holds and that the tooling selects SDKs by: the port, its version, the engine version, the revision of the engine sources, the configuration, and one slice for each system and environment with its architectures, binary interface, toolchain, C++ runtime, oldest system version, graphics APIs, capabilities, linkage, `static` for every slice that apps link, and files, such as `shaders`, the folder of the full shader packages of 3D that every app build strips, besides the host tools with the system and architecture they run on. An app build never compiles the engine, so a missing slice, a slice of other engine sources or another configuration stops it with the `haylen sdk build` command to run.

## The tooling of a port

The command line `haylen` finds every platform through two contracts of `tools/haylen/extensions`, which a port implements in a Python package of its private repository:

| Contract | What it does | Entry point group |
| --- | --- | --- |
| `EnginePort` | Builds the engine of the platform and installs its SDK. `describe` returns a `PortDescription` with the name, the contract version, the version of the port, the tools it needs, the host tools of the tooling that its SDK carries, such as the content tool `haylen-content` of the desktop port, and its `EngineTarget`s. `check_environment` finds the tools that one of its targets needs on this machine. `build_sdk` takes an `SdkRequest` with the targets, the configuration, the architectures, the revision of the engine sources and the folder, builds the engine, installs the SDK and returns its `SdkManifest`. The `operations` of the description name its optional operations: `join` offers `join_sdks`, which `haylen sdk join` calls with an `SdkJoinRequest` to join SDKs of the port that hold different slices into one, and `slicesOnly` takes the `slices_only` of an `SdkRequest`, which `haylen sdk build --slices-only` sets to build the slices without the parts that all of them share. | `haylen.engine_ports` |
| `PlatformBackend` | Builds apps against that SDK. `describe` returns a `PlatformDescription` with its `AppTarget`s, its operations, its tools, its contribution types, the sections of `platforms` in `haylen.json` it reads, where a setting whose schema gives a `default` takes it when the app leaves it out, and the `DeviceGroup`s that `haylen devices` shows its devices in. `check_app` stops an app whose choices of `haylen.json` contradict a target before the SDK or the app builds. `check_environment`, `prepare`, `build` and `verify` turn a resolved product into a generated project, a built product and a verification report, and `devices`, `run`, `package`, `sign`, `test`, `check` and `prebuild` are optional operations, which the `operations` of the description name. The operation `prebuild` takes a `PrebuildRequest` and builds the engine part of a plugin into the checked binaries of its target that [`haylen plugin package`](../reference/commands.md#plugin-package) writes. A backend that runs apps names the architectures of the device that `app run` plays on with `run_architectures`, such as the ABI of a connected Android device, or None for the default architectures of the target. The UI tests of `test` and the start check of `check` receive the build of the app from the pipeline and call it with the architectures of the device they run on, once they checked what they can. | `haylen.backends` |

Both kinds of target hold a `Target`: its name, its system, its environment (`device`, `simulator` or `host`), its architectures with their binary interfaces, its toolchain and its oldest system version. An `EngineTarget` adds its C++ runtime, its graphics APIs, its shader languages and the capabilities of the system that the engine uses there, the `Capability` values `dynamicLibraries`, `executableMemory` and `processes`. An `AppTarget` of a backend adds the platform name of plugins, its default architectures, the kinds of apps it builds, its hosts, its content profile and the capabilities it needs. The registry matches a backend target with the port target that builds its engine by those properties and capabilities, never by their names, so the two pieces of a port can name their targets as they like. Installing one never implies the other, and `haylen doctor --target <name>` shows both with what this machine lacks. Every value that a backend or a port builds for the tooling, such as a `PlatformDescription`, a `Target` or an `EnvironmentReport`, takes its fields by name alone, so a field that its contract adds stops a backend or a port that does not give it with an error that names the field.

```python
PlatformDescription(
    name="my-platform",
    contract=Contract.BACKEND,
    version="1.0.0",
    targets=(target,),
    operations=operations,
    tools=("cmake",),
    contribution_types=MappingProxyType({}),
    plugin_parts=MappingProxyType({}),
    override_sections=MappingProxyType({}),
)
```

Each contract has its own version, `Contract.ENGINE_PORT` and `Contract.BACKEND`, apart from the version of the engine and of its SDKs. An extension that declares another version stops every command that needs it with a sentence that names both versions, and the registry never tries another extension in its place. The core of the tooling never imports a backend or a port by name, so the internal ones of `tools/haylen/platforms/<name>/` register through the same entry points as a private one.

The Python package of a port declares its two classes in its `pyproject.toml`:

```toml
[project]
name = "haylen-console"
version = "1.0.0"
requires-python = ">=3.15"

[project.entry-points."haylen.engine_ports"]
console = "haylen_console.console_port:ConsolePort"

[project.entry-points."haylen.backends"]
console = "haylen_console.console_backend:ConsoleBackend"
```

The package goes into the Python environment that runs the tooling, such as a uv project of the private repository that depends on the Haylen checkout through a path and runs `uv run haylen`. Installing it runs its code with the trust of the developer who installs it. Its targets then take part in every command, such as `haylen sdk build --target console` and `haylen app run --target console`, and its backend generates the project of the platform with the tool that the SDK of the console requires, which may be CMake with `haylen_add_app` or another build system.

## The public API of ports

A port reaches the engine through the headers of `engine/include/haylen/port/`, in the namespace `haylen::port`, and the other public headers of the engine, which every SDK installs. It never includes a header of `engine/src` or compiles a source of the engine, so a port builds against an SDK as well as against a checkout. The API is stable in the sense of the [API policy](../tools/api-policy.md#the-api-of-ports), and `port::Contract::kVersion` names its version, which the `CONTRACT` of `haylen_port` must match.

| Header | What it gives a port |
| --- | --- |
| `Contract.hpp` | `port::Contract`, the version of the contract of ports. |
| `Process.hpp` | `port::Process`, which starts the process with the `port::Process::Runtime` of the port through `start` and finds the services of the contract that the runtime reaches through `findService`, such as `haylen.core.Embedding` and `haylen.platform.EventQueue`. |
| `Provision.hpp` | `port::Provision`, a service of the plugin contract that the port provides for a capability it has, with its provider. |
| `CheckingDevice.hpp` | `port::CheckingDevice`, which makes the checking device, which draws nothing and checks every call against the contract of `gpu::Device`. |
| `Device.hpp` | `port::Device`, the device of the API `port` that a port with a graphics API of its own defines. |

The value types that the API takes are public too, such as `platform::Display`, `platform::WindowStyle`, `platform::SystemFont`, `platform::PixelDensityCap`, `gpu::Surface` and `gpu::DeviceOptions`.

## The platform runtime

The runtime of a port does what every platform layer does, as the [architecture guide](../core/architecture.md#layers) describes:

1. **A window** that the port provides as `haylen.platform.Window`, whose surface part opens the window for each graphics API that the player tries and describes the surface that the device of that API draws into, while the player keeps its own service window, launch stack and development session, so the style of the window, the share of the text input between the editors and the plain keyboard and every other part that the engine holds of a window stay the same on every platform.
2. **The services** of the platform with the function that opens the package that ships with the app, a `port::Process::Runtime`, which the runtime hands `port::Process::start` once, before anything else of the engine runs.
3. **A runtime** that holds the entry point of the process and drives the player through `core::EmbeddingClient`, the client of `haylen.core.Embedding`, which `port::Process::findService` finds once the process started. It runs the launch phases of the plugins of the process with `launch` at the points of its system that they name, as the [plugins guide](../core/plugins.md#launch-phases) describes, and ends with the status of `getExitStatus` when it returns `false`. It calls `create` with the command line and what its runtime allows, `start`, which opens the window for the graphics APIs of the app in order until a device starts, then, at every refresh of its display, `offer` of the `haylen.platform.FrameDriver` that `port::Process::findService` finds with the time of the refresh and the seconds since the refresh before, and `frame` with the seconds of the start that the driver answers when the refresh plays a frame, which replaces a device that stopped working and plays nothing while the device cannot take the frame, and `destroy` when the app ends, and `shutdown` where its system reports the end of the process. It hands the events of its window and its system to the `haylen.platform.EventQueue` that `port::Process::findService` finds, each input with the moment its system took it in `Event::time`, which `platform::InputClock::ago` gives from the age of the input, whose event `resized` resizes the device to the surface of the window, and hears through `listen` when an app starts, fails to start, stops or finishes a frame. A runtime that runs no launch phase itself still starts the plugins of the process, since the first app runs the phases that are left. A port maps the lifecycle of its system onto the events of the engine: a suspend of the console is the event `suspended` and its resume the event `resumed`, which move the app between the states that the [lifecycle guide](../core/lifecycle.md) describes.

The runtime reaches the system of the console through its SDK, or through SDL 3 where the maker of the console provides its port of SDL to licensed developers. A runtime on SDL can start from the SDL platform layer of the engine, `engine/src/runtime/sdl/`, as a copy in the private repository that it moves onto the public API, and keep its own changes there.

The system of a port, which it provides as `haylen.platform.System`, reports the operating system `'port'`, the value `SystemClient::Os::Port`, and the platform name of `PLATFORM` tells which platform it is. A console on a TV reports the device kind `tv`.

### The services of a port

Every platform, of the engine or of a port, provides the services of the plugin contract of the capabilities it has, and a capability that it lacks has no provider, so the engine answers in one place for it and an empty implementation never reads as one that worked. The field `provisions` of `port::Process::Runtime` lists them, each made with `port::Provision::of` from a provider of the contract, and its field `openBundledPackage` opens the package that ships with the app. The plugin of the runtime of the port provides them to every plugin. Every port provides `haylen.platform.System`, `haylen.platform.UserData` and `haylen.platform.SystemDisplays`, and `port::Process::start` refuses a runtime without them or without the function that opens its package, and one that provides a service twice or a service that the table marks as provided by the engine, while the client of a capability that the port leaves out answers with the sentence of the description. A port that follows its system, such as its theme or its languages, does so in a plugin of the process, which starts and stops with the process. The platforms of the engine provide their services the same way, so the table is also the map of what each platform offers.

```cpp
port::Process::Runtime runtime{.provisions = {}, .openBundledPackage = [] { return io::Package::openFolder("app"); }};
runtime.provisions.push_back(port::Provision::of(std::make_shared<ConsoleSystem>()));
runtime.provisions.push_back(port::Provision::of(std::make_shared<ConsoleUserData>()));
runtime.provisions.push_back(port::Provision::of(std::make_shared<ConsoleDisplays>()));
port::Process::start(std::move(runtime));
```

| Service | What it covers | What the engine answers without it |
| --- | --- | --- |
| `haylen.audio.Output` | The output that plays the mix of each app, through an `audio::OutputProvider`, as [the audio output of a port](#the-audio-output-of-a-port) describes. | A mixer that keeps time without sound, as a device that nobody hears would play. |
| `haylen.platform.AudioSession` | The audio session of a system that decides how the sound of an app shares the speakers with other apps, through a `platform::AudioSessionProvider`, which applies the state that the audio plugin combines from the requests of the app and answers whether the system gives back the sound that an interruption took. | The sound of every app plays along with the others. |
| `haylen.platform.AudioRoute` | The route of a system output that the audio library of the engine opens, through a `platform::AudioRouteProvider`: whether headphones play it, which the binaural voices of the panning model `auto` follow, and its speakers where the audio session opens fewer channels than the route has unless the app asks for them, which the mixer asks for the channels of its layout, or every channel of the route, before it opens the output, while a route that opens every channel itself answers 0 channels, and the count of the moves of the route that the audio library does not hear itself, such as headphones plugged into the jack of the same sound card. | The output opens with the channels that the system gives it, and the headphones stay unknown. |
| `haylen.core.Executor` | The threads that run the jobs of every engine of the process, such as the cores that a console gives each kind of work, through a `core::ExecutorProvider`, which runs each turn of a pool that a job system posts on a thread of that pool and then releases it, as [scopes](../core/plugins.md#scopes) describe. | The job system of each engine runs its jobs on the worker pools of Varn. |
| `haylen.localization.Formatter` | The numbers, dates and lists that the system writes in a language and the calendar of a language, through a `localization::FormatterProvider`, as [the formatter of each platform](../core/localization.md#the-formatter-of-each-platform) describes. | Every function that formats fails with `unsupported`, until the app adds a plugin that provides one. |
| `haylen.platform.Accessibility` | The screen reader, which takes the tree of accessible elements of the interface of the app as updates of the elements that changed, and its announcements, through a `platform::AccessibilityProvider`. The screen readers of the engine take the roles, states and actions of the interface of the engine, and fail with `unsupported` on menus, scroll areas, links, modal elements, live regions and text that a reader moves through by character. A platform whose screen reader reaches no window of an output reads the trees of outputs in the tree of the window while the engine turns the mirror on through `setOutputMirror`. | A tree that nobody wants, and announcements that nobody hears. |
| `haylen.platform.BackgroundAudio` | Whether the app declared to the system that it plays audio in the background, and running its frames there while it plays, through a `platform::BackgroundAudioProvider`. | Every app plays in the background, with frames that keep running there. |
| `haylen.platform.BackgroundHolds` | The time that a platform which suspends apps in the background gives an app to finish what it started there, such as the writes of the storage when the app goes to the background or stops, through a `platform::BackgroundHoldsProvider`. A hold lasts until its owner ends or it is released, or until the system ends that time, which the hold hears through its expiry. | Every app keeps running in the background, so its writes finish without a hold. |
| `haylen.platform.Links` | The links of a platform that starts a new process of the app for every link, as Windows and Linux do, whose new process hands its link to the instance that runs, through a `platform::LinksProvider`. | No process forwards a link, since the platform hands the links to the app that runs. |
| `haylen.platform.NativeCalls` | The native parts of plugins in the language of the platform, which take the calls of apps with their byte buffers and data views, are told when the app gives a call up and hear the failures that stopped the app, through a `platform::NativeCallsProvider`. The native parts answer through `haylen.platform.NativeReplies`. | Calls that fail with the code `noHandler`, unless an engine part or a C++ app added a handler of the method to `haylen.platform.BridgeHandlers`. |
| `haylen.platform.NativeReplies` | What the native parts of plugins answer from any thread: the results of calls, the events of plugins and the ends of screens, through the `platform::NativeRepliesClient` that `port::Process::findService` finds. An event without a name fails with `invalid`. | Provided by the engine. |
| `haylen.platform.Screens` | The screens of plugins in the language of the platform, such as a paywall or a sign-in flow, which show over the app until they end with one result through `haylen.platform.NativeReplies`, through a `platform::ScreensProvider`. | Screens that fail with the code `noHandler`, unless an engine part added an opener to `haylen.platform.ScreenOpeners`. |
| `haylen.platform.Network` | Why the platform blocked a connection and what the project lacks for network access, through a `platform::NetworkProvider`, which the sockets of the engine tell the person when they fail. | Nothing to explain. |
| `haylen.platform.Sockets` | The TCP client of a platform whose apps open no connection of their own on the event loop of the engine, such as a console, through a `platform::SocketsProvider` whose `connect` returns a `haylen.platform.SocketConnection` and reports what happens to it on the frame thread: `opened`, `received` with each piece of bytes, `ended` when the server ends its side, `failed` with a sentence and `closed` once at the end. The TCP sockets of `haylen::net::Socket` connect through it, with plain bytes, TLS or TLS without verification, and a connection that the service refuses fails and closes as an attempt that failed. | The sockets connect on the event loop of the engine with the socket driver of Varn. |
| `haylen.platform.WebSockets` | The WebSocket client of a platform whose apps open no connection of their own, such as the page of a browser, through a `platform::WebSocketsProvider` whose `open` returns a `haylen.platform.WebSocketConnection` and reports what happens to it on the frame thread. The WebSockets of the engine and the development connection connect through it, and the platform applies its own limits to messages. | The WebSockets connect on the event loop of the engine with the socket driver of Varn. |
| `haylen.platform.WebTransports` | The WebTransport client of a platform, through a `platform::WebTransportsProvider`, which the WebTransport connections and sessions of the engine connect through. | The plugin `haylen.net.quic` of the engine provides it over QUIC. |
| `haylen.platform.PeerConnections` | The WebRTC connections of a platform, each one between this device and one other player with its three data channels, through a `platform::PeerConnectionsProvider`. | The optional plugin `haylen.net.webrtc` provides them, and the WebRTC sessions of an app that removes it cannot connect. |
| `haylen.platform.CrashReports` | The native crashes of the process, which the next start of the app reads as reports, through a `platform::CrashReportsProvider`. | The handlers of the engine for the `SYSTEM_API` of the port write the reports. |
| `haylen.storage.SharedContainer` | The folder of each app group, which the apps of one developer and their extensions share, through a `storage::SharedContainerProvider`. | The app shares no files with other apps. |
| `haylen.platform.System` | The name of the platform, what the device and its operating system are, read once in the process, and whether the device has a pointer and a keyboard that repeats held keys, through a `platform::SystemProvider`. The engine adds the architecture and the width of pointers of its build and the GPU of its graphics device. | Required. |
| `haylen.platform.SystemDisplays` | The displays of the device with their modes for exclusive fullscreen, the display that shows the window, the frame of the window, and on a platform that hides displays until the person lets the app see every screen, as a browser does, whether it hides some and the request for them, which answers on the frame thread with a `haylen.platform.Answer`, through a `platform::SystemDisplaysProvider`. The engine lists them with the displays that plugins add through `haylen.platform.Displays`. | Required. |
| `haylen.platform.SystemFonts` | The fonts of the system, which draw the characters that no font of the app holds, through a `platform::SystemFontsProvider`. | No font of the system. |
| `haylen.platform.SystemVideoDecoders` | The decoders of video files of the platform, which open every file that no decoder of a plugin recognizes, through a `platform::SystemVideoDecodersProvider` whose `open` takes the lent `haylen.io.PackageReader` of a file on a worker of the I/O pool and returns a `haylen.platform.VideoReader`, which the video releases with the reader. A reader hands over its frames as RGBA8 pixels and its sound as interleaved samples, each valid until its next read. | No decoder of the platform, so every video that no decoder of a plugin opens fails with the code `unsupported`. |
| `haylen.platform.SystemState` | What the system tells the engine whenever it changes, which the runtime reports from any thread: the theme, the battery, the power saving mode, the thermal state, the time zone, the languages, the accessibility settings, memory warnings, the links that open the app and the actions of the screen reader. The plugin of the runtime provides it for every port, so a port only reports into it through the `platform::SystemStateClient` that `port::Process::findService` finds. The interface of the engine takes the actions that focus, activate, increment and decrement an element, and the other actions fail with `unsupported`. | Provided by the engine. |
| `haylen.platform.Clipboard` | The clipboard of the system: writing text with the answer of the system, the text that the app may read at once for a paste into a field, and a read for the app that may ask the person first and answers with the text, through a `platform::ClipboardProvider`. | No copy or paste, so writes and reads answer `Unsupported` and the clipboard reads as empty. |
| `haylen.platform.Gamepads` | The controllers of the platform in their slots, read once for each frame with their name, the labels of their face buttons, the USB ids of their maker and product where the system reports them, which the mappings of `haylen.input.GamepadMappings` read, their buttons with the count of their presses, so a tap between two frames still reaches the app, their sticks, triggers, motion sensors and touchpads, the motion sensors that the requests of the app run while it is in the foreground and the rumble of their motors, through a `platform::GamepadsProvider`: the gamepads of SDL, GameController on UIKit, the input events of GameActivity on Android and the controllers that the page posts in the Worker mode of the web. | No controller connects, rumbles or runs its sensors. |
| `haylen.platform.TextInput` | The text field of the system, which edits the field that the UI focuses with the keyboard and the input methods of the system, follows it as it moves, hears the fields on the screen so a tap focuses one at once, hands back what the person types as the `textEdited` and `textAction` events of `haylen.platform.EventQueue`, tells the password and autofill services of the system the content type and the form of each field and when a form was sent, hands back the values that they fill into the fields of a form as `textAutofilled`, and shows the edit menu of the system, whose commands come back as `textCommand`, through a `platform::TextInputProvider`: the hidden fields of UIKit, AppKit, Android and the page, and the text events of SDL on Windows and Linux. | The app types through the key and character events of the window. |
| `haylen.platform.Outputs` | The outputs of the app on the displays that do not show its window, through a `platform::OutputsProvider`: `open` answers at once with the reason of a platform that cannot show the output, the runtime posts `outputChanged` to `haylen.platform.EventQueue` whenever the report of an output changes, and the report holds the `haylen.platform.GpuSurface` that the GPU device draws the output into or its ending. A platform whose device needs a surface of its own for a display that a plugin provides makes it in `prepareSurface`, and the platform that connects external displays only to an app that asks, as iOS 27 does, follows `setExternalDisplays`. | Every output ends with the ending `unsupported` and the reason that the platform shows the app on the display of its window alone. |
| `haylen.platform.NativeViews` | The native views of plugins that the `nativeView` nodes of a GUI show, through a `platform::NativeViewsProvider` whose `create` makes the view that a plugin added under its name and returns a `platform::NativeViewProvider`, which takes the place of its node in every frame, its parameters, the focus and the input of a picture, and tells the engine when it is ready, fails, measures its content, takes or leaves the focus of the keyboard or sends an event of its plugin, with `getStacking`, which tells how the views stack with the GUIs, and `openOverlay`, which returns a `platform::NativeOverlayProvider`, a transparent surface right over a view that the GPU device draws the content of the GUIs over the view into. The `output` of the options of a view and of `openOverlay` names the output whose window shows them, or 0 for the window of the app. | Every `nativeView` node shows its placeholder. |
| `haylen.platform.NativeViewMakers` | The makers of the native views of the engine parts of plugins, through a `platform::NativeViewMakersProvider` whose `add` keeps a `platform::NativeViewMakerClient` for a view of a plugin, which makes the `platform::NativeViewContentClient` of each node with a child window of the window of the app or the frames of a stream. | A maker that a plugin adds never makes a view. |
| `haylen.platform.Desktop` | A desktop of windows: the style, background, frame, mouse passthrough and drag of the window and following the window as it moves, through a `platform::DesktopProvider`. | A window that fills its screen or the place that the system gives it, without a style of its own. |
| `haylen.platform.NativeHandles` | The window and the views of the app as the system knows them, with whether the frame thread is the main thread of the system, for the engine parts of plugins, through a `platform::NativeHandlesProvider`. | A window without handles, of the system `none`. |
| `haylen.platform.MainThread` | The main thread of the system, where the engine part of a plugin runs work that the handles of the window need, through a `platform::MainThreadProvider`. | A part that runs no work on the main thread, whose `run` answers `unsupported`. |
| `haylen.platform.WindowsMessages` | The messages of the queue of the window of the app on Windows, which the hooks of plugins see first, through a `platform::WindowsMessagesProvider`. | A platform without messages of Windows, whose `add` answers `unsupported`. |
| `haylen.platform.DeviceScreen` | What the screen of a phone, a tablet or a TV holds around the app: the safe area, the orientation and its lock with the answer of the system, the status bar, the navigation bar, the gestures of the system at its edges, a fold and cutouts, through a `platform::DeviceScreenProvider`. | A landscape screen, safe everywhere, whose window does not turn, so a lock answers `Unsupported`, without a status bar, a navigation bar, gestures, fold or cutouts. |
| `haylen.platform.FrameDriver` | When the frames of the app start: the runtime offers every refresh of its display with `offer`, and the driver answers whether the refresh plays a frame and the seconds that the frame advances, through the `platform::FrameDriverClient` that `port::Process::findService` finds. The driver of the engine follows the frame rate of the app, and a plugin of the process that wraps it, such as an XR runtime, decides instead, as [the frame driver](../core/architecture.md#the-frame-driver) describes. | Provided by the engine. |
| `haylen.platform.EventQueue` | The events of the window and of the player that the runtime hands the app: keys by the names that scripts use, text, the mouse, touches, the edits of native text fields and what happens to the window and the app, such as a resize, a suspend and a request to quit. The runtime posts an event from any thread with `post`, which the player handles at its next frame, or hands it on the frame thread with `handle`, through the `platform::EventQueueClient` that `port::Process::findService` finds. A key that Haylen does not know, a value that its enum does not hold and more fingers than an event carries fail with `invalid`. | Provided by the engine. |
| `haylen.core.Embedding` | The player that the runtime drives, through the `core::EmbeddingClient` that `port::Process::findService` finds: the launch phases of the process, the creation of the player for the command line with what the runtime allows, the start, the frames, the suspend, the resume and the end of its apps, the end of the process, the status that the process exits with and the reports of each app that starts, fails to start, stops or finishes a frame, which a listener hears on the frame thread until its owner ends. A command line without the program and a listener without a callback fail with `invalid`. | Provided by the engine. |
| `haylen.platform.UserData` | The folder of the user data of each app, the folder of its caches, which holds what the engine can make again, such as compiled pipelines, or an empty path where the platform keeps none, committing the user data where the platform saves only on request, such as the database of a browser, and the sentence that keeps the apps from it while something else holds it, through a `platform::UserDataProvider`. | Required. |
| `haylen.platform.StartScreen` | A screen of the platform that still covers the app while it starts, such as the loading page of the web, through a `platform::StartScreenProvider` whose `showProgress` takes the bytes of the content that the start waits for and answers whether the screen shows them. | The [update screen](../content/content.md#the-update-screen) of the engine shows the progress. |
| `haylen.platform.TurnScreen` | A platform whose system may turn and resize the window of an app with the device and the person, whatever orientations the app takes, as iPadOS and the large screens of Android do: whether the system leaves the shape of the window free now, whether the window fills its screen, and the screen that asks the person to turn the device, which the engine shows while such a window fills its screen in the shape of the other orientation than the one of the app, through a `platform::TurnScreenProvider`. | Windows that take the orientations of the app, as the windows of phones do. |
| `haylen.platform.Window` | The window that the app draws into: the size and scale of its framebuffer, fullscreen on the display and in the mode of a `FullscreenTarget` that the engine found among the displays, which answers with a `haylen.platform.Answer`, the title, the cursor, the mode of the mouse, closing, whether an app may end itself, the splash screen, the halts of the debugger, focus, the screen saver, the frame rate and the pixel density cap, through a `platform::WindowProvider`. | Required, since the player starts no app without it. |
| `haylen.platform.WindowSize` | The size that the app asks for a window without a desktop to place it on, such as a window of visionOS in the space around the person, through a `platform::WindowSizeProvider`. | A window that fills its screen and keeps its size, unless `haylen.platform.Desktop` places it. |
| `haylen.xr.SystemRuntime` | The runtime of XR of the system, such as the headset of a console, which the engine adds to the registry `haylen.xr.Runtimes` after its runtime `inline`, through an `xr::SystemRuntimeProvider` whose `getRuntime` hands a `haylen.xr.Runtime`, whose sessions report their views, the images and composition layers they show, their sources of input, the bounds of the area that the person walks in, their blend modes and the hands, planes, meshes and anchors that they publish through the `xr::TrackingClient` of the session, as [the guide of XR](../xr/xr.md#runtimes) describes. | Only the runtime `inline` and the runtimes of plugins run sessions. |

### The package that ships with the app

The function `openBundledPackage` of the `port::Process::Runtime` of a port opens what the console package holds with `content::BundledPackage::open` of `haylen/content/BundledPackage.hpp`, as every platform of the engine does. It takes the files of the package, the bootstrap that `content::Bootstrap::find` returns and a function that opens the files of the content store of the app by its identifier. Those files are a `content::StoreFiles` of `haylen/content/StoreFiles.hpp`, which the port writes over the storage of its console, such as a save area or a cache partition, so the content that the app downloads lands where the console lets it keep data. A release build opens its protected release there, and a Debug build plays the files as they are. The test port keeps its store in a folder of the machine with `TestPortStoreFiles`.

```cpp
std::shared_ptr<haylen::io::Package> ConsoleRuntime::openBundledPackage() {
    return haylen::content::BundledPackage::open(ConsolePackage::open("app"), haylen::content::Bootstrap::find(), [](std::string_view identifier) {
        return std::make_unique<ConsoleStoreFiles>(identifier);
    });
}
```

The store files have no Lua binding. A port opens the package before any engine or Lua runs, because the required content downloads while the start of the app holds, and store files of a script would carry every byte of every shard through the Lua state.

### The notices of the app

Every app carries the [licenses of what it links](../tools/distribution.md#the-notices-of-an-app). The port takes part in three places:

1. Its `port.cmake` names the license of each library that it brings with `haylen_license`, with the file of its text and the targets that carry its code, such as a target of `RUNTIME_LIBRARIES`. The SDK of the port then installs the text with those of the engine, and a missing file or an id that another library took, such as one of the engine, stops the configuration.
2. Its engine port of the tooling hands `SdkLicense.installed` to `SdkSlice.of`, and its backend writes `ProductLicenses.files` of the product into the package of the app.
3. Its runtime opens the folder with those files in the function `openNotices` of `port::Process::Runtime`, which a worker calls when the app reads its licenses first. A port without the function answers `unsupported`.

```cmake
haylen_license(console-codec NAME "Console Codec" SPDX BSD-3-Clause FILES "${CMAKE_CURRENT_LIST_DIR}/codec/LICENSE" TARGETS console-codec)
```

```cpp
runtime.openNotices = [] { return io::Package::openFolder("licenses"); };
```

### The audio output of a port

The audio output is the service `haylen.audio.Output`, which plays sound. The engine mixes every voice of an app into blocks of interleaved 32-bit float samples, and an `audio::OutputProvider` takes them to the speakers of the console. The mixer calls `open` with the sample rate, the channels and the latency the app asks for, and the mix to read, a `haylen.audio.Mix`. The output answers with a `haylen.audio.Playback` that reports its own format: its sample rate, its channels, its period in frames and the periods it keeps ahead of the speakers. The channels are 1, 2, 4, 6 or 8, which play the speakers of mono, stereo, quad, 5.1 and 7.1 in the order of the layouts of the mixer, and the engine refuses another count with a sentence. The engine converts the mix to that format, and apps read the latency from the periods. The output tells the channels of its route through `getRouteChannels`, the channels that it opens for a request of `0` channels, which a mix that follows the output asks for. The mixer reads them before it opens the output and once per frame, and opens the output again once the mix would play other channels on the route, such as when the person plugs in speakers. It counts the moves of its route through `getRouteChanges`, such as to headphones that the person plugs in, and the engine publishes `audioRouteChanged` whenever the count grows, while the first speakers that the output learns count no move. The mixer opens the output on a thread of its own, so `open` may wait for the system, and fails with a sentence when the console refuses sound, which the log shows while the app goes on without sound.

The mixer opens, starts, stops and releases every playback on one thread of its own, one call after another, so each of them may wait for the console without holding a frame. On a platform without threads they run on the frame thread. The playback reads the mix from the one thread it plays on, between `start` and `stop`, and `stop` returns once no read runs anymore. That thread is the audio thread of the system, or the run loop of the port on a platform without one, which reads a period after each frame. Each `render` of the mix asks for one period at most and returns its samples, which stay valid until the next call, and the call neither allocates nor locks. A playback that stops working later, such as one whose speakers the person unplugged, says why through `getFailure`, the log shows the reason and the mixer opens the output again once `getRouteChanges` grows or the app comes back to the foreground, and one that waits for a gesture of the person before it plays says so through `isLocked`. While the system holds the sound, such as for a phone call, `isInterrupted` returns `true`, so the voices pause and the app hears `audioInterrupted` and later `audioResumed`. A playback whose `canRest` returns `true` is stopped once the app played nothing for some seconds and starts again with the next sound or press, which saves the power of the console, while one without that function keeps playing. The mixer releases the playback when it closes the output, and the playback reads the mix no more after it stops.

```cpp
class ConsolePlayback final : public haylen::audio::PlaybackProvider {
  public:
    explicit ConsolePlayback(haylen::audio::MixClient source) : mix(source) {}

    haylen::audio::PlaybackClient::Format getFormat() noexcept override {
        return {.sampleRate = 48000, .channels = 2, .periodFrames = 256, .periods = 3};
    }
    void start() noexcept override; // The audio thread of the console copies the samples of "mix.render(256)" into each period.
    void stop() noexcept override;
    void release() noexcept override {
        stop();
        delete this;
    }

  private:
    haylen::audio::MixClient mix;
};

class ConsoleAudioOutput final : public haylen::audio::OutputProvider {
  public:
    haylen::audio::PlaybackClient open(const haylen::audio::OutputClient::Request& request, haylen::audio::MixClient mix) override {
        auto* playback = new ConsolePlayback(mix);
        return playback->getClient();
    }
    std::uint32_t getRouteChannels() noexcept override {
        return 2;
    }
    std::uint32_t getRouteChanges() noexcept override {
        return 0;
    }
};
```

The test port provides an output whose run loop reads one period after each frame, at a rate and a period of its own, and its app checks that the output plays with the latency of that output.

## The GPU device

### A graphics API of the engine

A platform whose graphics API the engine already has names it in `GRAPHICS_APIS`, and the engine compiles that device as it does on its own platforms. The device still needs a surface it knows:

- The [OpenGL device](../graphics/opengl.md) draws through the `gpu::GlContext` that the platform makes. A port whose console runs OpenGL 4.3 core or OpenGL ES 3.0 implements `gpu::GlContext` in its runtime, hands it over in a surface of the kind `Gl` and needs no device code.
- The [Vulkan device](../graphics/vulkan.md) makes surfaces for the windows of Windows, Linux and Android only, and needs Vulkan 1.1. A console with Vulkan whose surface is of another kind needs a device of its own.
- The [Direct3D 12 device](../graphics/direct3d.md) is written against the Direct3D 12 of Windows and compiles HLSL when programs are made, with `d3dcompiler_47.dll`. A console whose graphics API differs from it keeps an adapted copy as its device of the API `port`.

### A device of its own

A port whose graphics API the engine has no device of defines the class `port::Device` of `haylen/port/Device.hpp`:

```cpp
#include "haylen/port/Device.hpp"

#include "ConsoleDevice.hpp"

namespace haylen::port {

std::unique_ptr<gpu::Device> Device::create(const std::optional<gpu::Surface>& surface, const gpu::DeviceOptions& options) {
    return std::make_unique<ConsoleDevice>(surface, options);
}

} // namespace haylen::port
```

The device implements the whole contract of `gpu::Device`, waits for its frames in flight or answers `canTakeFrame` with `false` while the GPU runs as many as it keeps, and reports `Api::Port` from `getApi` and `Language::Port` from `getLanguage`. It takes the images of other owners, such as those that the runtime of an XR session shows, through `importImage`, or refuses them as the devices of the engine do where no runtime of the platform hands it any, as the [RHI guide](../graphics/rhi.md#images-of-other-owners) describes. It shows the frames of the buffers of its platform that a video stream hands it through `importFrame` and reports their kinds in `Capabilities::frameImports` and their formats in `Capabilities::frameFormats`, or reports none and refuses every frame, as the section [frames of buffers of the platform](../graphics/rhi.md#frames-of-buffers-of-the-platform) describes. It returns the objects of its graphics API from `getNativeHandles`, as far as the fields of `gpu::NativeHandles` name them, and meets the `requests` of its `gpu::DeviceOptions` through the parts that its graphics API has, as the section [runtimes that draw with the device](../graphics/rhi.md#runtimes-that-draw-with-the-device) describes. It hands its images and buffers through `getNativeImage` and `getNativeBuffer` and opens the native scopes of `beginNativeScope` and `endNativeScope`, where a plugin records commands of its graphics API between the passes of a frame or inside one, as the section [native scopes](../graphics/rhi.md#native-scopes) describes. It compiles a pipeline that names a queue, of a render program or a compute program, in the background where its graphics API can and answers `getPipelineState` with `Compiling` until the pipeline compiled and with `Failed` when it did not, or compiles it when it makes it and answers `Ready`, as the [RHI guide](../graphics/rhi.md#objects) describes. The `gpu::Device::Preparation` that its `prepareProgram` returns tells when the stages of the program compiled, and an empty one says that nothing waits. It counts the pipelines it made in `getPipelineCounts` and writes those that its driver compiled in `keepPipelines`, through a `gpu::PipelineFile` made from `pipelineCache` of its `gpu::DeviceOptions`, or does nothing there where its system keeps them itself, as the section [pipelines that outlive the run](../graphics/rhi.md#pipelines-that-outlive-the-run) describes. It reports in `Capabilities::maxBufferSize` the most bytes that its graphics API gives one buffer, which must be more than 0, since the engine refuses every larger buffer, and every texture that fills with a color and needs more, with a sentence that names the size and that limit. The language `port` reads storage buffers, so the programs of its target compile with `HAYLEN_STORAGE_BUFFERS`, and the device binds the read-only storage buffers of the bindings at the set and the binding of each `StorageBinding` and reports in `Capabilities` how many each stage reads, at least `gpu::Device::kMinStorageBuffers`, and the largest one, as the [RHI guide](../graphics/rhi.md#storage-buffers) describes. It runs the compute programs of its target where its graphics API has compute, with the storage images, the writable storage buffers and the compute passes that the section [compute](../graphics/rhi.md#compute) of the RHI guide describes, and reports `compute` with its limits in `Capabilities`, or reports `compute` as `false` where its API has none, so the renderers do the same work through render programs and the rule classes refuse every compute call, as on WebGL2. Its runtime hands it the window in a surface of the kind `SurfaceKind::Port`, whose `window` and `display` hold whatever native handles the device reads. The factory prefers the API `port` to every other API of the build, and the [RHI guide](../graphics/rhi.md) lists what each part of the contract asks of a device.

Three promises hold when something goes away before the device is done with it:

- A `gpu::Device::Readback` may be destroyed before its copy finished. One that outlives its device hands over what had finished by then or throws once in `poll`, so nothing asks it forever.
- The device runs the release of each frame that `importFrame` took once, on the frame thread. As the device goes, a lost one too, it runs the release of every frame that it still holds.
- A surface may lose its pixels without a new size, such as a window that the person minimized. A pass into it then draws nothing and throws nothing, and the device finds the pixels again by itself once they are back. A surface that the platform takes away goes through `detachSurface` and `attachSurface`, and a new size through `resizeSurface`.

A device can start as the checking device of `port::CheckingDevice::create`, which reports the API it is given, so the runtime of a port runs apps before its device draws, as the test port does.

### Why the API and the language are reserved values

The enums `gpu::Api` and `gpu::Language` stay closed, with one value for every port: `Port`. A build targets one platform, so it holds at most one port, and one reserved value names its device in every build. The closed enums keep their one table of names each, `core::EnumNames<gpu::Api>` for the APIs and the names of the languages in shader packages, so `haylen.json`, `--graphics-api`, the shader packages and Lua all read the same names. They keep the arrays that the engine indexes by language, and the validation of `window.graphicsApis` stays in the engine library, which runs before any device exists and never links the devices. A registration of APIs at run time would need tables of names that grow while the app runs, which the validation of `haylen.json` could not read, for a choice that a build makes only once. The name of the platform comes from the platform name and from `getAdapterName` of the device instead.

## Shaders

`haylen-shaderc` compiles the shaders of the engine into packages with the code of every language of the build, as the [shader guide](../graphics/shaders.md) explains. The compiler is public and writes only public languages, so a port compiles its own code from one of them:

1. `SHADER_LANGUAGES` names the language its tool reads, such as `spirv` for SPIR-V or `hlsl5` for HLSL text, and every package of the engine carries it.
2. The build hands `SHADER_COMMAND` to `haylen-shaderc` with `--port-from` and `--port-command`, and the compiler runs it once for every distinct stage of the first language of `SHADER_LANGUAGES`, with the file of the code of the stage and the file to write after its arguments. The command compiles the stage with the shader compiler of the SDK of the console, through a translator such as SPIRV-Cross where that compiler reads another language, and writes the result, which the compiler stores as the target `port` of the package.
3. The device then receives the code of the `port` target as bytes in `StageCode::bytecode`, with the descriptor set and the binding of each slot.

The target `port` has the stages and the bindings of the target it reads, with the set and the binding of each slot, and its sources hold the bytes that the tool wrote. The test port shows the smallest shader tool, `engine/tests/data/port/port-shaders.cmake`, which copies the SPIR-V code of each stage as the code of the port.

The shaders of apps take the `port` target the same way. The SDK of a port lists its shader tool among its host tools with the name `port-shaders`, whatever the suffix of its file, as the test port does with `port-shaders.cmake`. When the SDK of the target of an app holds that tool for this machine, the tooling hands it to `haylen-shaderc` the same way for every shader of the app, a CMake script through `cmake -P`, with the first language that `shaderLanguages` of `share/haylen/haylen-port.json` of the SDK names.

```json
{
  "targets": {
    "port": {
      "vertex": {"source": 4, "entry": "main"},
      "fragment": {"source": 5, "entry": "main"},
      "blocks": {"0": {"set": 0, "binding": 0}},
      "textures": {"0": {"set": 1, "binding": 0}},
      "samplers": {"0": {"set": 1, "binding": 1}}
    }
  }
}
```

The custom shaders of apps are packages too, which the tooling compiles. The backend of a port runs the shader tool of the SDK of the port, one of its host tools, on the `.shader` files of an app before it packs the app for the console, since the device of the port reads only the `port` target.

## Testing a port

The test port has two apps. The smoke app of `engine/tests/data/port-app` checks that the raw runtime of the port plays an app with the player of an engine tree, with its threads, its refused capabilities, its device and its sound. The end-to-end app of `tools/tests/data/test-port-app` checks that the backend of the port builds, verifies and runs an app with a file of content and the linked part of a plugin. The command `haylen engine test --engine-port` builds the engine with the test port of `engine/tests/data/port` in `build/engine/<host>-port-<config>` and plays the smoke app on it. The test port has the platform `test-port`, a runtime that plays the app without a window, services that answer like a console without plugins, and a device of the API `port` that `port::CheckingDevice` makes, which checks every call of the engine against the contract and runs the code that its shader tool wrote. The test port runs threads with the `PUMP` loop of Varn, which its frames pump, and builds the target `port` of Varn with the drivers of the desktop that need no network and an external driver of processes of its own, which starts nothing. Its services provide an audio output, which its run loop reads after each frame. They open the package of the app with `content::BundledPackage::open` and the store files of `TestPortStoreFiles`, written from the public headers alone, while the engine test `BootstrapTest.OpensItsStoreInTheFilesThatAPortGives` opens a protected release through the same call and checks that its store keeps every file in the store files it was given. The app checks the platform, the operating system and the graphics API, that `io.popen` refuses to start a program, since the test port does not allow `processes`, that `ffi.cast` of a Lua function refuses to make a callback, since it does not allow `executableMemory`, and that the module `process` runs on the external driver. It checks in a trace that its jobs run on a worker of the pools rather than on the thread of the frames, draws shapes, sprites and text until its sound plays through the output of the port with the latency of that output, and quits with the status `0`. The command `haylen engine test --engine-port --sanitizer thread` plays the same app under ThreadSanitizer. The runtime fails a run that played no sound. It needs no SDK, so it builds on the desktops of the public repository and keeps the mechanism working for every port.

```sh
haylen engine test --engine-port
```

The tests of the tooling prove the other half with the fake backend and the fake engine port of `tools/tests/support`. The fake port names its target differently from the target of the fake backend, so the tests show that the registry matches them by what they describe, refuses a port that lacks a capability of the backend, refuses an extension of another contract version and resolves products for a platform that the core never names. Run them with `uv run pytest tools/tests`, as the [testing guide](../tools/testing.md) describes.

### The proof of an external port

The proof of an external port checks both halves together, installed the way a private repository installs them. The folder `engine/tests/data/port` is also the Python package `haylen-test-port`, which registers both halves. Its engine port `testport.port_engine:PortEngine` builds the SDK of the test port with `HAYLEN_PORT_DIR` and `HAYLEN_BUILD_SDK=ON`. A port names its own compilers, so both halves of this one name Clang on Linux, as the engine port of the desktops does. Its backend `testport.port_backend:PortBackend` declares the target `test-port`, the contribution type `testPort.part` and the section `platforms.test-port`. Neither the command line nor the core names them.

The test `tools/tests/extensions/test_external_port.py` copies the package to a temporary folder outside the repository. It makes an environment with uv that holds the tooling of the checkout and the package in editable mode, since the engine port reads its CMake port from the folder of its project. Then it runs the `haylen` of that environment:

1. `haylen doctor --target test-port` finds the backend and the engine port and matches them by their system, environment, toolchain and binary interfaces, while their target names differ.
2. `haylen sdk build --target test-port --config Debug` builds the SDK of the test port. Its slice takes the capabilities of `share/haylen/haylen-port.json`, and its shader tool becomes a host tool.
3. `haylen app build`, `app verify` and `app run` build the app of `tools/tests/data/test-port-app`. Its CMake project calls `haylen_add_app`, which calls the app function of the port, and links the part of its plugin, a C++ source that Lua calls through `native.load`. The verification checks that the executable holds the content of the app and adds the part. The app checks the platform, the operating system, the graphics API, a file of its content and the answer of its plugin, plays without a window and quits with the status `0`.
4. The files of the command line, the core and the internal backends are the same before and after, and none of them names `test-port`.

The same test checks the failures that a port meets, each with its typed error and its sentence: a machine without CMake (`missingToolchain`), a backend of another contract version (`incompatibleExtension`), a plugin without an implementation for `test-port` (`unsupportedTarget`), an operation that the backend does not declare, such as `package` (`missingOperation`), an architecture that the target does not build (`unsupportedTarget`), and an SDK whose slice lacks its shader packages of 3D or its CMake package (`incompatibleSdk`). It builds the engine, so the usual run of the tests leaves it out, and the job `port` of continuous integration runs it on Linux. The variable `HAYLEN_JOBS` sets the jobs of its builds.

```sh
HAYLEN_JOBS=4 uv run pytest -m port tools/tests/extensions
```

The test port includes only public headers of the engine and compiles no source of the engine, which the test `tools/tests/repository/test_port_headers.py` checks, so it proves that a port builds on the public API of ports alone.

A port tests its own device the way the engine tests its devices, with the conformance suite and the reference images of `engine/tests/gpu`, which the testing guide also describes. The engine builds those tests for desktops, the web and Android, so a port builds them with the toolchain of its console in its private repository and runs them on a development kit.

## Continuous integration

The public continuous integration of Haylen never sees the SDK of a console, and its job `port` runs [the proof of an external port](#the-proof-of-an-external-port), which checks the mechanism of ports and their tooling without one. A port runs its own builds and tests on private runners, such as self-hosted runners of its private repository on machines that hold the SDK and reach a development kit:

1. Check out Haylen at the commit the port supports and the port next to it.
2. Install the Python package of the port into the environment of the tooling, and build the SDK of the console with `haylen sdk build`.
3. Build the player and the GPU tests of the port with the toolchain of the console and `HAYLEN_PORT_DIR`.
4. Run them on the development kit, and keep logs, captures and reference images in the private repository.

Keep the runners, their secrets and their logs private, since they hold what the license of the SDK covers.

## Getting access to an SDK

The maker of each console gives its SDK, its development kits and its documentation only to studios that it approves, under a non-disclosure agreement, the NDA. A studio applies to the developer program of the console, usually as a company with a game to show, and receives the SDK, the development hardware and the requirements that a game passes before release once it is approved. Everything after that happens under the agreement, in the private repositories of the port and the plugin. A studio that holds the agreement of a console can also ask the SDL project for its private port of SDL 3 for that console, which the SDL maintainers share after they confirm the agreement.

## A port step by step

These steps are the same for every console:

1. **Get access.** Apply to the program of the console, sign its agreement and receive the SDK, the development kit and the documentation.
2. **Make the private repositories.** Create one for the port, such as `haylen-console`, with `port.cmake`, a `runtime/` folder for the window, the entry point and the services, a `gpu/` folder for the device when the console needs one, a `tools/` folder for the shader command, the CMake toolchain file of the SDK, the Python package of its engine port and its backend, and the scripts of its continuous integration. Create another one for the console plugin.
3. **Build the test port first.** Run `haylen engine test --engine-port` on a desktop to see the mechanism work, and read `engine/tests/data/port`, the smallest complete port, before writing your own.
4. **Write the runtime.** Implement the window, the runtime and the services that [the platform runtime](#the-platform-runtime) lists, on the SDL port of the console or on its SDK alone. Start every service with the answer its contract gives for a platform that lacks it, then fill in the services the console has.
5. **Choose the GPU device.** Name a graphics API of the engine in `GRAPHICS_APIS` when the console runs one, or write `port::Device` for its own graphics API, as [the GPU device](#the-gpu-device) explains. Start from the device of `port::CheckingDevice::create`, so apps run before the console draws.
6. **Write the shader command.** Pick the language of `haylen-shaderc` that the shader compiler of the SDK reads, name it in `SHADER_LANGUAGES`, and make `SHADER_COMMAND` write the compiled code into the `port` target, as [the shaders section](#shaders) shows.
7. **Write the engine port and the backend.** Implement `EnginePort` so `haylen sdk build` installs the SDK of the console with its manifest, and `PlatformBackend` so `haylen app build` generates and builds the project of an app with the tool of the SDK, as [the tooling of a port](#the-tooling-of-a-port) explains, and check both with `haylen doctor`.
8. **Build and play.** Build the SDK, then play the app of `engine/tests/data/port-app` on the development kit until it quits with the status `0`.
9. **Run the GPU tests.** Build the conformance suite of `engine/tests/gpu` with the toolchain of the console and run it on the kit until every reference image matches.
10. **Play real apps.** Play the test project of `samples/tests` and the sample games on the kit with a controller, and fix in the port what differs from the other platforms.
11. **Write the console plugin.** Bring users and sign-in, achievements, the store, the saves of each user, the storage quota and the setup of controllers with their glyphs through the plugin contract, so apps reach them from Lua and C++.
12. **Meet the requirements of the console.** Every console has rules that a game passes before release, such as how it suspends and resumes, how users sign in, where it saves, and what it shows when a controller disconnects. The runtime and the plugin carry them, so apps meet them without code of their own.
13. **Pack the app.** The `package` operation of the backend puts the app package, or its protected release, inside the package of the console with the packaging tool of the SDK, and the runtime opens it through `content::BundledPackage::open` in the function `openBundledPackage` of its `port::Process::Runtime`, as [the package that ships with the app](#the-package-that-ships-with-the-app) describes.
14. **Automate it.** Run steps 8 to 10 on private runners for every commit of Haylen that the port follows, as [continuous integration](#continuous-integration) describes.

## Other platforms

The steps above fit any platform. What decides between a port and a platform of the repository is the license of its SDK:

- **A platform whose SDK is public**, such as a new operating system for phones, computers or TVs, becomes a platform of the repository: a platform folder under `engine/src/runtime/`, on SDL where SDL supports it, a GPU device under `engine/src/gpu/` when its graphics API is new, and a backend and an engine port under `tools/haylen/platforms/<name>/` with their template and their entry points in `pyproject.toml`, as `AGENTS.md` describes.
- **A platform whose SDK is private**, such as a console or a device under an agreement, becomes a port, with everything this guide describes kept in its private repositories.

Every port, whatever the platform, implements the same parts of the engine:

| Part | What the port gives |
| --- | --- |
| Entry point and frames | The runtime that starts the process with `port::Process::start`, drives the player through the `create`, `start`, `frame` and `destroy` of `haylen.core.Embedding`, and posts the events of its window to `haylen.platform.EventQueue`. |
| Window | The window of `haylen.platform.Window`, with the size and scale of the framebuffer, the pixel density cap, focus, closing, the screen saver and the frame rate, and the surface of each graphics API. |
| Input | Controllers through `haylen.platform.Gamepads`, and the keyboard, the mouse and touch where the platform has them, handed to the player as events with the [time of the input](../input/input.md#the-time-of-an-input), and the text field of the system with its keyboard through `haylen.platform.TextInput`. |
| Files | The package that ships with the app, the folder of user data of `haylen.platform.UserData`, and the folder of the content store. |
| System | The name of the platform and the device kind of `haylen.platform.System`, the displays with the outputs of `haylen.platform.Outputs` where the platform shows the app on other displays, the safe area of the screen where it has one and the reports of `haylen.platform.SystemState`, such as the theme, the battery and the languages. |
| Lifecycle | The app states `active`, `inactive` and `background`, suspend and resume, and low memory, handed to the player as events. |
| Audio | The `haylen.audio.Output` of the services, which plays the mix of each app on the audio system of the console. |
| Graphics | A device of the engine named in `GRAPHICS_APIS`, or `port::Device` with the shader command. |
| Optional services | The services of [the services of a port](#the-services-of-a-port) that the platform has, such as video, the gamepads and the native parts of plugins, while the engine answers for each one it lacks. |
| Tooling | The engine port that builds the SDK and the backend that generates, builds, verifies, runs and packages apps. |

## Limits

- Every dependency of the engine must build with the toolchain of the console, such as Varn with Lua, libuv for a port that takes its loop, Poco with its TLS stack, SDL where the port uses it, and the libraries of fonts, images and audio. A dependency that needs a change for a console gets it in the private repository of the port, through a patch of its own.
- Native plugins have parts for the platforms they list in `platforms`, so a plugin that a console app uses gets its console part in a private repository too, and a plugin that does not list the platform of the port fails the build of that platform.
- The backends of the repository build apps for the platforms of the repository. Apps of a port build, run and pack only through the backend of the port, with the tools of the SDK of its console.
