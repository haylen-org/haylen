# 🏛️ Architecture

This guide explains how Haylen is put together. It covers the libraries that the engine builds, where each module lives and how subsystems plug into the engine as plugins. It shows how the platform layers, the GPU devices and the renderers stack under the engine, how a frame runs and which thread owns what. It also covers how GPU resources and Lua values are released, what an app package is, and what the web runtime offers to a browser editor. It is written for people who work on the engine and for C++ developers who extend it. If you only write Lua, start with the [Lua guide](lua.md) and the [Lua API reference](../lua-api/README.md).

## Libraries and products

The folder `engine/` is a CMake project of its own. It builds these targets, and the [embedding guide](../tools/embedding.md) explains how another project uses them.

| Target | Alias | What it is |
| --- | --- | --- |
| `haylen-engine` | `haylen::engine` | The static library with the whole C++ API, the core of the engine, which holds nothing of Lua. It draws through `gpu::Device` and reaches the platform through the services of the plugin contract and the `core::Engine::Setup` that the player hands it. It never includes SDL or a graphics API and never calls the APIs of the operating system. Of the content format it holds only the reading side, which opens, verifies, decrypts, decodes and downloads releases. |
| `haylen-<plugin>` | | The static library of each [optional built-in plugin](plugins.md#optional-built-in-plugins), named after its id, such as `haylen-physics3d-jolt` for `haylen.physics3d.jolt`, with the subsystem and the dependencies that only it uses, such as Jolt Physics. The option `HAYLEN_PLUGIN_<ID>` of each builds it, and its Lua module joins `haylen-lua` with it. A program holds only the plugins that its list of built-in plugins names, so an app that removes one never links it. |
| `haylen-plugins` | | The interface library that links every optional built-in plugin of the build, which the tests, the content tool and the engine library of an SDK take. |
| `haylen-built-in-plugins` | | The object library that defines `core::AppPlugins::getBuiltIns` with every optional built-in plugin of the build, for the players, the tests and the benchmarks. A generated app defines the list itself with the plugins that it keeps. |
| `haylen-built-in-modules` | | The object library that defines `lua::AppModules::getEntries` with the Lua module of every optional built-in plugin of the build, next to `haylen-built-in-plugins` in the programs that run Lua. |
| `haylen-content-writer` | | The static library with the writing side of the content format: `ContentBuilder`, `ReleaseBuilder`, `ShardWriter`, `CatalogWriter`, `ManifestWriter`, `ChannelWriter`, `RecordSealer`, `Compressor`, `Chunker`, `RecordCache` and `SigningKey`, with the modules of the scripts compiled by the `content::ModuleCompiler` that it receives. Apps never link it. The content tool, the tests, the fuzzers and the content benchmark link it, and it builds only for them. |
| `haylen-content-tool` | | The static library of the content tool in `engine/tools/content/`, in the namespace `haylen::tools::content`, on top of `haylen-content-writer`. The tool `haylen-content` and the tests link it, and only desktop hosts build it. |
| `haylen-model-tool` | | The static library of the model tool in `engine/tools/model/`, in the namespace `haylen::tools::model`, on top of the format library of the engine. The tool `haylen-model` and the tests link it, and only desktop hosts build it. |
| `haylen-tool-common` | | The static library of what the host tools share in `engine/tools/common/`, in the namespace `haylen::tools::common`: `CommandLine`, which reads the words of a command line and the options of a command through the type that describes them, and prints a failure as one sentence. |
| `haylen-portable-runtime` | | The static library with the parts of the runtime that compile on every platform: `platform::Process`, `platform::Player`, `platform::ServiceWindow`, the embedding and the event queue of the contract, the keyboard translator, the gamepad slots, the memory warning flag and the state that the platform reported last. Since they compile everywhere, the headless platform runs them as every platform does. The runtime, the headless platform and the benchmarks link it. |
| `haylen-system-readers` | | The static library with the parts of the platform folders that call nothing of their system, such as `linux::SystemReader`, which reads the files of Linux, and `android::GamepadStates`, which keeps the state of the controllers of Android. They compile on every platform, so the tests of every host link the library, and the runtime of each platform takes its own parts from it. |
| `haylen-cldr` | | The static library of `cldr::Formatter` in `engine/src/runtime/cldr/`, which writes numbers, dates and lists by the data of the CLDR in `engine/data/cldr-locales.json`. It is the formatter of the headless platform and of Linux, and the runtimes of Apple platforms, Android, Windows and the web write with it what their system lacks. |
| `haylen-gpu` | `haylen::gpu` | The static library with the registry `gpu::Devices` and the GPU device of every graphics API that `HAYLEN_GRAPHICS_APIS` names, each in its folder under `engine/src/gpu`, such as `vulkan`, whose `device.cmake` adds it to the library. The runtime and the GPU tests link it, and the SDK merges it into the runtime. |
| `haylen-runtime` | `haylen::runtime` | The object library that turns the engine into an app. It holds the services of one platform folder, which CMake picks when it configures the build, and the [platform layer](#layers), which opens the window, runs the frames, reads the input and holds the entry point. The [SDL platform layer](#the-sdl-platform-layer) runs every platform but Android, and the entry file of each platform folder calls it, with `main` on Linux, `WinMain` on Windows and `haylen_main` on Apple platforms. The web enters through `main` of `platform::web::Main`, which runs the SDL platform layer on the page and the [worker layer](#the-worker-layer) in the Worker mode. Android runs on the [Android runtime](#the-android-runtime) of its platform folder, whose entry point is `GameActivity_onCreate`, and a [port](../platform/ports.md) brings the runtime of its own platform. |
| `haylen-lua` | `haylen::lua` | The static library of the Lua layer, in `engine/lua/`: the public toolkit of bindings in `engine/lua/include/haylen/lua/`, the binding of every context, the Lua modules, the runtime of the scripts of an app and the Lua development tools. It links the engine and the Lua runtime of Varn and reaches the engine only through its public C++ API, so an app without Lua never links it. Lua apps link it through the player, and a C++ app links it only when its `cpp.lua` is `true`. |
| `haylen-headless-runtime` | `haylen::headless` | The object library with the headless platform, a device without a screen, a GPU or an audio device whose window draws through the null GPU device `gpu::NullDevice`. The tests, the headless player, the benchmarks and the content tool use it. Only desktop platforms build it. |
| `haylen-headless-player` | `haylen::headless-player` | The static library of the headless player with the headless platform, `engine/src/runtime/headless/Player.cpp` with its entry point `Main.cpp`, which plays an app package on the headless platform with the app that `core::Application::create` of the program makes, for automatic runs. It holds no app, so a program links it next to the app it runs and takes its `main` from it, and only desktop platforms build it. |
| `haylen-server-runtime` | | The object library of the [dedicated server](../network/dedicated-server.md) in `engine/src/runtime/server/`: its options, the stop signals of the system, the health checks with their metrics and the loop that plays the app at a fixed tick rate on the headless platform. The tests reach its parts without its entry point, and only desktop platforms build it. |
| `haylen-server-player` | `haylen::server` | The static library of the dedicated server with its entry point `Main.cpp`, which links the headless platform instead of the runtime, so a server holds no window, no GPU device and no audio device. It holds no app, so a program links it next to the app it serves and takes its `main` from it, and the desktop SDK installs it as `haylen-server`. |
| `haylen-player` | `haylen::player` | The object library of the Lua player, `engine/lua/src/player/ApplicationFactory.cpp`, which defines the app of every Lua app and links the Lua layer. Lua apps, the player executable and the headless player link it next to the runtime, and C++ apps never do, so every app defines `core::Application::create` and `core::Application::configureProcess` once. The SDK installs it as the object `haylen-player`. |
| `haylen` | | The player executable. It links the runtime with `haylen::player` and runs any app package. |
| `haylen-headless` | | The headless player of Lua apps, which links `haylen::headless-player` with `haylen::player` and plays any app package, such as the test project. It builds with the player on desktop platforms. |
| `haylen-server` | | The dedicated server of Lua apps, which links `haylen::server` with `haylen::player` and plays any app package at a fixed tick rate. It builds with the player on desktop platforms. |
| `haylen_add_app` | | The CMake function that builds the binary of an app for the current platform, from the content that the tooling prepares, as the [embedding guide](../tools/embedding.md#haylen_add_app) describes. |

Every app defines the static function `haylen::core::Application::create()`, which `haylen/core/Application.hpp` declares, exactly once. In `engine/lua/src/player/ApplicationFactory.cpp`, the object of `haylen::player`, it returns a `lua::Application`, which runs `source/main.lua`. A C++ app returns its own `core::Application` from its sources and never links the player. A C++ app without Lua links only the engine and the runtime, so it holds no Lua, no Lua module of Varn, no module reload and no Lua debugger. It keeps everything of the core in development: the reload of assets, of `haylen.json` and of shaders, the console, the statistics, the inspector window and the captures of the GPU. A C++ app whose `cpp.lua` is `true` links the Lua layer too, and its application runs Lua by delegating to a `lua::Application`, as the [Lua guide](lua.md#extending-the-engine-from-c) shows. The consumer project of `haylen engine consumers` builds a C++ app without Lua, checks that none of its programs holds a symbol of Lua and runs it on the headless platform with its own application.

## Source layout

Public headers live in `engine/include/haylen/<module>/`, and the code that implements them lives in `engine/src/<module>/`, with the same folder names. The namespace of a context follows its folder. So `engine/include/haylen/core/Engine.hpp` declares `haylen::core::Engine`, and `engine/include/haylen/ui/Ui.hpp` declares `haylen::ui::Ui`.

Everything specific to 2D sits under a `2d` folder on both sides. Each folder under `2d` maps to a namespace with the suffix `2d`, which is also the name of its Lua module. So `engine/include/haylen/2d/graphics/Renderer2D.hpp` declares `haylen::graphics2d::Renderer2D`.

Everything specific to 3D sits the same way under a `3d` folder of the headers, the sources, the tests and the Lua layer, with the suffix `3d` on its namespaces and Lua modules. So a renderer of 3D in `engine/include/haylen/3d/graphics/` lives in `haylen::graphics3d`, and its binding in `engine/lua/src/3d/graphics/` lives in `haylen::lua::graphics3d`. The reader of glTF keeps the name `haylen::gltf`, because glTF is 3D by nature, and the core of XR, which every dimension can use, is the context `haylen::xr` in `engine/src/xr/`, with the hosts of each platform in `engine/src/runtime/<platform>/xr/`. The dimensions stay apart: 2D and 3D never include each other, the GPU devices and `graphics` include neither, the renderer of 3D includes no physics and no navigation, and the public headers of XR include no framework of a platform, such as SwiftUI, ARKit, Java or OpenXR. The math of every dimension lives in the dimension-agnostic context `math`. What the spatial structures of both dimensions share lives in the dimension-agnostic context `spatial`, whose class templates take the bounds of a dimension from `math`, so `spatial2d` and `spatial3d` hold one algorithm for each structure.

The contexts of both dimensions stand in one order of layers, from the bottom: `nodes`, `spatial`, the readers of formats `gltf` and `tiled`, `procedural`, `animation`, `lighting`, `graphics`, `physics`, `navigation`, `particles` and `terrain`. A context includes only the contexts of its dimension that stand below it, so neither dimension has a cycle and a plugin replaces a context without touching the ones below it. An adapter that joins two contexts lives in the higher one: `physics2d::TileCollision2D` builds the bodies of a map of `tiled`, `graphics2d::TileMapRenderer2D` draws it, `physics2d::BodyOccluders2D` gives `lighting2d` the occluders of a body, and the components of the node trees live in the context of what they show. The Lua modules and the tests join several contexts at once, as the plugins do.

This table names the main classes of each folder. The headers of a folder list all of its public classes.

| Folder | What it holds |
| --- | --- |
| `core` | `Engine`, with the error screen it draws when a script fails, and `Application`. `Scene`, `SceneLoad`, `SceneView`, `LoadingView` and `SceneManager`, with the `TransitionEffect` interface and the effects that renderers offer it by name. `ProcessMode`, `AppConfig`, `FrameClock`, `FrameQueue`, `JobSystem` with `TaskHandle`, `InplaceFunction`, `FunctionRef` and `SerialQueue`, `TimerScheduler` and `MotionReduction`, and `Snapshots` with `StatePart`, which save the state of a simulation by its steps. The tweens: `Tween`, `PropertyTween`, `Timeline`, `TweenManager`, `EasingRegistry`, `TweenTrack`, `PropertyTrack`, `TweenProperty`, `TweenMotion` and `TweenScheduler`, the tweens of a simulation that its steps advance. `Signal` with `Connection`, `ScopedConnection` and `ConnectionScope`, `Lifetime` with `LifetimeSource`, and `EventBus`, whose events are registered types. The type registry: `TypeRegistry`, `TypeDescriptor`, `TypeBuilder`, `Variant` with `VariantMath` and `FunctionTraits`, which [types](types.md) explains. The containers `ObjectPool`, `RingBuffer` and `FloatBuffer`, and `LiveObjects`, the objects that a plugin follows without owning them. `Log`, `Json` with `JsonValidator`, `JsonReader`, `JsonNumber` and `JsonBytes`, `MessagePack` with `MessagePackReader`, `MessagePackWriter` and `MessagePackTimestamp`, `ByteReader` and `ByteWriter` with `ByteOrder`, `Utf8`, `Fnv1a` and `Version`, with `WideText` for the UTF-16 text of Windows. The plugin contract: `Kernel`, the kernel of the process, with the `EngineHolds` that keep the engine of the process running without a window, `Plugin` with `PluginDefinition` and `PluginSet`, `Names`, `ContractChecks`, and the clients and providers of the services of the kernel, which [plugins](plugins.md) explains, with the kernel itself in `src/core/kernel/`. |
| `ai` | `StateMachine`, `BehaviorTree` with its `Blackboard` and the behaviors of added kinds, `UtilitySelector` with `ResponseCurve`, `InfluenceMap`, `Perception`, and the plugin `AiPlugin` with the kinds of behavior nodes and the shapes of curves of plugins, which Lua sees as `haylen.ai`. |
| `animation` | What the animation of both dimensions shares: the enums `Loop` and `Interpolation`, the `Event` of a clip, the `Playhead` that moves the time of every clip player, and `StateGraph` with `StateGraphPlayer` and its `Target`, which the animators of 2D and 3D implement, and `AnimationPlugin`, which keeps the tracks and the blend nodes of plugins, as [animation](animation.md) explains. Lua sees it as `haylen.animation`. |
| `plugins` | `BuiltInPlugins`, which adds the built-in plugins to the plugin set of an engine. |
| `math` | `Vec2`, `Vec3`, `Vec4`, `Mat3`, `Mat4`, `Quat`, `Plane3D`, `Transform3D`, `DualQuat`, the 3D shapes `Ray3D`, `Segment3D`, `Box3D`, `Sphere3D`, `Obb3D`, `Capsule3D`, `Triangle3D` and `Frustum3D` with `Geometry3D` and `RayHit3D`, `Rect2D`, `Insets`, `Color` with `ColorSpace` and `Photometry`, `Transform2D`, `FloatRange`, `Random`, `Noise2D`, `Noise3D`, `Easing` with `EasingCurve`, `Geometry2D` with `Circle2D`, `Segment2D`, `Polygon2D`, `Ray2D`, `Raycast2D` and `RayHit2D`, `MarchingSquares`, `Delaunay2D`, `Voronoi2D`, `PolygonSampler2D`, `Spline2D`, the 3D curves `Spline3D`, `CurvePath3D` with `CurveFrame3D`, `NurbsSurface` and `NurbsVolume`, `Spring`, `ShuffleBag`, `WeightedChoice`, `PoissonDisk2D`, `PoissonDisk3D`, the filters `LowPassFilter`, `MovingAverage`, `MedianFilter`, `HampelFilter` and `KalmanFilter`, and the scalar helpers of `Math`. |
| `io` | `Package` with the `PackageReader` that reads one of its files in ranges, `MemoryPackage` with the `MemoryReader` that reads bytes in memory as a file, `PackageWatcher` and the package paths of `Path`. The folder, zip, composite and overlay packages and their readers are private: `DirectoryPackage`, `FileReader`, `ZipPackage`, `ZipArchive`, `ZipReader`, `CompositePackage` and `OverlayPackage`, with `LentPackageReader`, which lends a reader through `haylen.io.PackageReader`, `ContractPackageReader`, which reads a file that the contract lends, and `ContractPackage`, which reads the files of a package that a plugin hands over through `haylen.io.Package`. |
| `content` | The public part of the protected content of release builds, in `haylen/content/`: `Bootstrap`, which a release build compiles in with the identity of the app, the format of the Lua bytecode that it loads, its trusted public keys and its key provider, the `ModuleCompiler` interface, which compiles the modules of the scripts of a release, the `KeyProvider` interface with `EmbeddedKeyProvider`, which holds the sealed content keys of the app, and `CompositeKeyProvider`, which asks several providers in turn. `ContentManager` brings content to the device, with the `Delivery` of each file, the `PackSource` interface of stores, the `Transport` interface that its downloads go through and the `Error` of failures. `BundledPackage` opens the package that ships with an app, with the `StoreFiles` of the content store that each platform or port gives it. Keys never reach Lua, so the bootstrap and the key providers have no Lua binding, and a plugin provides the transport and a platform or a plugin gives the store files before any Lua runs, so they have none either. The headers of the contract of the content, such as `TransportClient`, `PackSourcesClient` and `StoresClient`, give plugins of any language the transport, the sources of packs and the stores. |
| `content` (private) | The HPAK shards with `ShardWriter`, `ShardReader` and `ShardSet`, the virtual package of a manifest in `HpakPackage` and `HpakFileReader`, and `ReleasePackage`, which opens the app and content manifests of a release as one package. `ReleaseBuilder` builds the release of an app package into its two domains with the modules that a `ModuleCompiler` compiles, which `BytecodeCompiler` and `BytecodeAbi` of the Lua layer in `engine/lua/src/content/` do for Lua modules, `ContentBuilder` builds the shards and catalog of one domain with updates that reuse earlier chunks, and `RecordCache` is the build cache of sealed records. `Compatibility`, the local store, `HttpTransport`, the transport of the engine over HTTP, the downloader, the updater and the update screen live here too. The folder `crypto/` holds `Digest`, `Hasher`, `Aead`, `ContentKey`, `KeyRing`, `SigningKey` and `VerifyingKey`. The folder `format/` holds the wire formats: `ChunkRecord`, `ShardHeader`, `ShardIndex`, `ShardReference`, `Catalog`, `CatalogWriter`, `Manifest`, `ChannelDescriptor`, `Chunker`, `Compression`, `BinaryReader` and `BinaryWriter`. The [content guide](../content/content.md) describes them. |
| `storage` | `UserStorage` with its operations on the I/O pool, `SaveSlots`, `CloudSaves`, which moves the slots to the save backends of plugins, `ResumeState`, `Preferences`, `JsonSettingsSection`, the section of the settings that a C++ subsystem adds, the `StoragePlugin` that owns them, and the clients and providers of the services `Preferences`, `SettingsSections`, `ResumeStore` and `SaveBackends` of the contract with the interfaces `SettingsSection` and `SaveBackend`. The save slots and the preferences check with `StoredJson` that what they write fits JSON text. |
| `assets` | `Manager`, which loads, caches and preloads assets in groups, with `GroupManifest`, the format of the groups. It holds no asset type of its own: the plugin that owns a kind of object adds its types with `addType`, each an `assets::Manager::Type<T, Decoded, Resource>` whose typed loads `load<T>` and `loadAsync<T>` hand out a `T` made from the `Resource` that the cache keeps, and a plugin that changes how a type loads replaces it by its name with `replaceType`, which must make the same kind of object, until its owner ends. It accepts only the options that a type names, and it loads the dependencies that an asset type names, such as the images of an effect file, through the cache before it finalizes the asset. The `Source` interface tells it which files are on the device and brings the others, and the last source that `addSource` added and that lives answers, while without one every file is on the device. |
| `gpu` | `Device`, the graphics device of the RHI of Haylen, and `Surface`, the window it draws into. The device covers the buffers, images of every type with their mip levels, samplers, programs and pipelines that the renderers create, the passes with their color, resolve and depth stencil attachments and the draws they record, debug groups, the copies of render targets to the CPU, the programs it prepares ahead, the `Capabilities` that say what it can do, the shader `Language` it runs, and the `Api` it draws through, whose names `core::EnumNames<gpu::Api>` lists. The private `NullDevice` is the device of the headless platform. |
| `graphics` | The GPU layer for every dimension, over `gpu::Device`: `Device`, with its shared white texture, the name of its GPU, the reads of render targets and what every renderer takes from it, `GpuObject`, the owner of the objects a renderer makes on the GPU device, `FrameComposer`, which composes every frame from the entries of the renderers that are its `FrameSource`s, with the captures, the screen, the outputs and the reads of the screen, `ScreenCanvas`, which the parts of the engine without a dimension draw on the screen through, `Texture` with mipmaps and its `TextureResource`, `RenderTarget`, `BlendMode`, `Viewport`, `Gradient` and `Shader`, whose packages the private `ShaderResource` reads, checks and prepares ahead on the GPU device. `Image` fills, blits, crops, extrudes, bleeds and halves pixels, with `ImageFilters`, `ImagePalette` and `ImagePlaceholder`. `VectorImage` holds SVG images that rasterize at any scale. `Video` plays a `VideoFile` of the package into a texture with the `VideoDecoder` of the platform. `ExternalTexture` shows the newest frame that a producer pushed from any thread, such as a video or a video stream of a plugin, and `ExternalTextures` uploads the external textures that the app holds once a frame. |
| `text` | `FontLibrary`, the one owner of the fonts that an app names, with the fonts that the engine embeds, the families of names, the fonts of the system, the `FontFormats` that read font files and the `Typesetter` that its fonts share, which holds the `Shapers` and the `LanguageSegmenters` that apps and plugins add. `Font`, the interface of the fonts that shape and lay text out for any renderer, with the signed distance field `TrueTypeFont` shaped by HarfBuzz and the `BitmapFont` of BMFont files and grids. The private `FontFile` reads every TrueType and OpenType file through HarfBuzz, for `TrueTypeFont` and for the faces of the system, and draws the `FontFace` of a format that has faces of its own. `FontFamily`, `Style`, `Layout`, `Alignment` and `Direction`, with the `BidiParagraph` that orders a paragraph of mixed directions and the `Segmenter` that finds its graphemes, words and line breaks. Rich text: `RichText` with `RichTextDocument`, `RichTextOptions`, `RichTextRegistry` and `Effect`. The services `FontFormatsService`, `ShapersService`, `LanguageSegmentersService` and `FontFamiliesService` bring what plugins of any language add through the contract. The markup parser, the layout builder, the layout cache and the Thai phrase breaker are the private `MarkupParser`, `LayoutBuilder`, `LayoutCache` and `PhraseBreaker`. |
| `input` | `PlayerInput`, `Input` with `Touch`, `TouchPhase`, `GamepadState` and `InputDevice`. The enums `Key`, `MouseButton`, `GamepadButton` and `GamepadAxis` with their names in `Controls`, and `KeyModifiers`. `ActionMap` with `ActionMaps`, the `Triggers` and the `ActionSources` that plugins add to the actions, `GamepadMappings`, `VirtualInput`, `PointerEmulation`, `GestureRecognizer` with `Gesture`, `Recording` and `Playback`, and `AppTextField`. |
| `audio` | `Mixer`, which plays voices and music through named buses, `Sound`, `HrtfSet`, the responses of the ears of a head that binaural voices play, the effects `Analyzer`, `Bitcrusher`, `Chorus`, `Compressor`, `Delay`, `Distortion`, `EarlyReflections`, `Filter`, `Flanger`, `Gain`, `Limiter`, `PitchShift` and `Reverb` with their `Effect` interface, the audio `Session` and the `OutputSettings`. |
| `ui` | `Backend`, which owns the pointer, the keys, the text editing and the panes of the UI, `Gui` with its `Placement`, the typed events of its nodes in `NodeEvent` and `EventQueue`, `Context`, `Theme`, `Scaling`, `FocusNavigator`, the `AccessibilityTree`, and `Component` with `ComponentRegistry`, the description of each kind in `KindDescriptor` and `KindBuilder`, `PropertyReader`, `PropertyWriter` and `TextValue`. Collections are `Collection` with its cells, items, layouts and sources, and `CollectionIds` and `CollectionDiff`, which check and compare the ids of its items. `Scrollbar` and `Surfaces` paint the scroll bars and the surfaces of the theme, `ImageLibrary` keeps the pictures of the UI, and `MountLink` and `NavigationLink` tie a GUI and the navigation to the owner that made them. The built-in components live one class per file in `src/ui/components/`, grouped by family. They draw through the private `Widgets` and `Typography` helpers and the public `Surfaces`, and their text fields edit through `EditableText`, which keeps the document of `TextEditing` and the view of `TextView` of each field, where `TextFieldLayout` places the caret by the shaped text. |
| `platform` | `Bridge`, the channel of JSON and byte buffers to native code. `VideoStream`, `AudioStream` and `PluginStreams`, the streams that the native parts of plugins feed. `NativePlugin`, the plugins of `haylen.json` as the engine sees them. `System` with `SystemInfo`, `Theme` and `Battery`, and `Accessibility` with its settings and elements. `Screens` with `ScreenRequest`, the screens of plugins that take over the app until they end with one result. `Event` with `TouchPoint` and the `Pen` that a touch or a hover of a pen reports, `Displays` with the `Display` of every display of the device, and `Window` with `WindowPlacement`, the `Fold` of foldable and dual-screen devices, and the `FoldSimulation` that replaces it, with the `FullscreenTarget` that a fullscreen request names. `DevelopmentSession`, the development of a process with its `Extension`. The native libraries of `haylen.native` in `native/`: `NativeLibraries`, the libraries and callbacks of the process, `NativeSignature`, the C signature of a function, and `NativeCallback`, a C function that calls back into the app. The public Apple headers of the bridge and of native plugins live in `apple/`. |
| `net` | `Http` with its interceptors, `WebSocket` and the TCP `Socket` on the event loop of the job system, the transports of WebSockets and TCP sockets on the sockets of Varn or on the services `haylen.platform.WebSockets` and `haylen.platform.Sockets` of a platform, `HttpService`, which provides `haylen.net.Http` to plugins, and `SocketLink`, which ties a socket to the owner that opened it. The tests `NetworkLoopTest` of `tools/tests/repository/test_network_loop.py` fail on a thread that the network code starts and on a file of the engine that names Poco. |
| `conversation` | `Conversation`, the graph of a branching conversation read from `.conversation` files, `ConversationState`, one walk through it with its variables, visits, choices and saves, `Expression`, the conditions and assignments of its steps, and `Extensions`, the functions of expressions and the kinds of steps that plugins add. |
| `localization` | The `Catalog` of translated text, `LanguageTag`, the canonical form of a language tag of BCP 47, `PluralRules`, the `Calendar` arithmetic, the client of the formatter of each platform and the checks of its values in `FormatterRules`. |
| `nodes` | What the nodes of every dimension share: `NodeTree`, the base of the trees of each dimension with the hierarchy, names, tags, data, events, clones and components of their nodes, `Node`, the base of their handles, `Dimension` and `NodeEvent`, the events that the listeners of a node hear. The components of nodes: `ComponentType`, a kind of component with the `Phase` values it runs in, its dimensions and the type of its values in the type registry, `ComponentPool`, the arrays of the components of one type in one tree, `ComponentStore`, the components of a tree, `ComponentTypes`, the types by name, the `Component` handle, and `PropertyJson`, which turns the values of properties into the JSON of options and saves. `NodeSerializer`, which reads and writes the descriptions of nodes of both dimensions, and `Prefab`, a checked description. `MissingNode`, a change of a description whose node a prefab does not hold, which the loader of a save hears of. `PrefabContent`, the nodes that an asset builds, which its instances share and compare with as they save, `PrefabNode`, one node of them, and `PrefabKinds`, the asset types that a description names in `prefab`. `World`, the world of a scene, which holds its tree of each dimension and the parts that plugins keep in it, such as its physics worlds and its render world. |
| `procedural` | What the generators of every dimension share: `ScatterTypes`, which picks what stands at each point of a scatter, `TileRules`, which tiles may sit side by side, and `TileSolver`, the solver of Wave Function Collapse, which `procedural2d::WaveFunctionCollapse` and `procedural3d::WaveFunctionCollapse3D` give the grids of their dimension. |
| `spatial` | What the spatial structures of every dimension share, in headers alone: the class templates `HashGrid`, `AabbTree` and `KdTree`, which take the bounds of a dimension, `Rect2D` or `Box3D`, and the ray hit of its structures, `Space`, which gives them the geometry of those bounds, `SpatialHelper` with the checks and the order of hits of every structure, `GridRay`, the walk of the cells of a grid in either dimension, and `Neighbor`, an entry that a nearest query finds. The classes of `2d/spatial` and `3d/spatial` instantiate them once each. |
| `debug` | `Profiler` with `ProfileScope` and `ProfileSample`, `TraceRecorder` with `TraceSpan`, the `LogLine` records of the statistics window, the `Stats` snapshot, the `Counters` of the rendering that the frame composer and every renderer report as a `StatsSource`, the `StatsDisplay` that draws the compact statistics, `Monitor`, `Console`, `Breadcrumb`, and `ObjectCounter` with `TrackedObject` and `TrackedCount`, which count the objects of every type. |
| `2d/graphics` | `Renderer2D`, a source of the frame composer that `graphics2d::Graphics2DPlugin` runs and provides as a source-only service, with its text and rich text drawing, vector images, image blends and canvas overlays. `Sprite`, `SpriteBatch` with the `PartColors` of recolored sprites, and `StaticSpriteBatch`. `TileLayer`, which bakes grids of cells by chunks, and `TileMapRenderer2D`, which draws a Tiled map and bakes it again where its revisions say it changed. `AtlasRegion2D`, which shows a frame of an atlas or an animation on a sprite, `AnimatedBatch2D`, a sprite batch whose sprites play animations, and `SkeletonRenderer2D`, which draws the pose of a skeleton. `Stroke` with the private `StrokeBuilder`, `Mesh`, `Shape`, `Material`, `DrawOrder`, and groups and masks that render into pooled images. `Camera`, `CameraRig2D`, `PixelCanvas`, `Parallax`, `NineSlice`, `PostProcess` and `ImageBlend`. `SceneTransition`, the built-in scene transition effects. The private `VectorAtlas` keeps the rasters of vector images in shared pages. `NodeDrawer2D` draws trees of 2D nodes through the `DrawablePool2D` of each component type that a node shows, with the private types `SpriteComponent2D`, `TextComponent2D`, `FrameComponent2D` and `SkeletonComponent2D` of the components `sprite2d`, `text2d`, `frame2d` and `skeleton2d`, the last of which draws the pose of the animator of its node. |
| `2d/animation`, `2d/particles`, `2d/lighting` | `SpriteAnimation2D`, `SpriteAnimator2D`, `SpriteAtlas` with the frame data of `SpriteFrame`, `AtlasBuilder`, which packs atlases at run time, `BatchAnimator2D`, which plays the animations of the members of a batch, `Chain`, the skeletons of `Skeleton2D` with their `Clip2D`, the `Pose2D` of one character, which `graphics2d` draws, and `ClipPlayer2D`, which plays one clip. `Animator2D` is the handle of the `animator2d` component of 2D nodes, which plays the clips of a skeleton on a pose with layers, whose private type `AnimatorComponent2D` keeps the animators of a tree in one pool, and `animation2d::Animation2DPlugin` registers it with the nodes plugin. The particle `Emitter`, `System`, `Effect`, `Trail`, `Ribbon` and `ImageShape`, the `GpuSimulation2D` that the particles plugin keeps for the emitters on the GPU, with the private `GpuEmitter2D` of each such emitter, and the private `ParticlesComponent2D` of the `particles2d` component of 2D nodes. `Light` with `LightFlicker`, and `Occluder`. |
| `2d/physics` | The worlds of 2D physics over a swappable backend: the handles `World2D`, `Body2D`, `Joint2D` and the shapes of `CollisionShape2D`, `CollisionFilter2D` with 32 categories, contact and sensor events, `ContactListener2D` for C++ plugins, and the queries of a world, which `World2D` answers itself with a `QueryFilter2D` and returns as `RaycastHit2D` hits or lists of bodies through the private `WorldQueries2D`. A world checks every value and hands it to the `Simulation2D` that its `Backend2D` made, so the helpers and the Lua module work the same on every backend. The built-in backend `box2d` in `engine/src/2d/physics/box2d/` is the only code of the engine that includes the headers of Box2D or names its types, and its header `Backend2D.hpp`, which the plugin includes, holds nothing of Box2D. A handle keeps the key of its world. So once that world is gone, the handle reports `isValid() == false` and throws `std::logic_error` naming the destroyed world, even after a new world takes its slot and hands out the same ids. A world of `box2d` with more than one thread runs the tasks of its steps on the job system through the private `box2d::StepTasks2D`. The helpers built on worlds are `Rope2D`, `Ragdoll2D`, `Vehicle2D`, `TopDownVehicle2D`, `Character2D`, `Grabber2D`, `ForceField2D`, `Fluid2D`, `Terrain2D`, `Explosion2D`, `Fracture2D`, `PathPredictor2D` and `RayBatch2D`, which `World2D::raycastBatch` casts on the job system and `World2D::raycastBatchAsync` casts while the frames go on. `TileCollision2D` builds the bodies of the collision of a Tiled map, merges the solid shapes of a tile layer into chain loops and traces them again as the map changes, and `BodyOccluders2D` gives the occluders of the shapes of a body. Vehicles, force fields and fluids act in every step through the step hooks of their world. The [physics guide](../2d/physics.md) explains the system. |
| `2d/tiled` | Tiled maps: the `Map2D` model with its layers, objects and tilesets, `World` files, the edits of a `Map2D` with the revisions that tell which cells and layers changed, `MapWriter`, which writes maps as Tiled JSON, `MapQuery`, `AutoMapper` and `ObjectFactories`. The format reads and edits map data alone, and the contexts above it draw a map and give it collision. |
| `2d/nodes` | The retained tree of 2D nodes: `NodeTree2D` with its contiguous arrays of transforms, colors and layers, the `Node2D` handles that watch it, `NodeProperties2D`, `WorldState2D`, the world state of a node as of the last update, and `Placement2D`, the position, rotation and scale of a transform. The private `ListenerComponent2D` of the `listener2d` component places the listener of the audio at a node. |
| `2d/navigation` | `Grid` with `GridSearch` and `HierarchicalPathfinder`, `Graph` with `GraphSearch`, `DijkstraMap`, `FlowField`, `SourceGeometry2D`, `NavMeshSettings2D`, `NavMesh2D` with its queries, obstacles, links and rebuilds of tiles, `NavQueryFilter2D`, `NavObstacle2D`, `NavLink2D`, `NavRayHit2D`, `Crowd2D`, `SteeringAgent2D`, `Wanderer2D` and `Avoidance2D`, with the private parts of the folder: `NavTile2D`, `TileGrid2D`, `NavGraph2D`, `NavMeshQuery2D`, `ClearCell2D`, `CellLocator2D`, `TautPath2D`, `NavMeshFile2D` of the `.navmesh2d` format, `NavMeshState2D`, `CrowdState2D`, `BucketGrid2D`, `ConstrainedTriangulation` and `NavigationDrawing2D`. |
| `2d/spatial` | The spatial structures `HashGrid2D`, `QuadTree`, `AabbTree2D`, `KdTree2D` and `OverlapWorld` with the `SpatialRayHit2D` of their ray casts, and the grid algorithms `CellGrid`, `GridRay`, `Bresenham`, `FieldOfView`, `VisibilityPolygon`, `FloodFill`, `ConnectedComponents` and `UnionFind`. |
| `2d/procedural` | `Scatter` over a `Region`, `CellularAutomaton`, `DrunkardWalk`, `Dungeon`, `Maze`, `WaveFunctionCollapse` and `Autotile`. |
| `3d/animation` | `Track3D` with its keys and interpolations, `Clip3D` with its events and edits, and `ClipPlayer3D`. `Skeleton3D`, `Pose3D`, `PoseSampler3D`, `Skin3D`, `SkinWeights3D`, `Skinning3D`, `PoseBatch3D` and `MorphTargets3D`. `Animator3D` is the handle of the `animator3d` component of 3D nodes, whose private type `AnimatorComponent3D` keeps the animators of a tree in one pool, and `animation3d::Animation3DPlugin` registers it with the nodes plugin, next to the private `BoneAttachmentComponent3D` of the `boneAttachment3d` component, which places a node at a bone of the pose of the animator above it. The private `GltfClip3DReader` makes the clips of a glTF document, and `GltfNodeNames3D` names its nodes for clips and skeletons alike. |
| `3d/graphics` | `Camera3D` with `DepthConvention3D`, `MeshData3D` with its checks, normals and MikkTSpace tangents, `MeshBooleans3D`, which joins, cuts and intersects meshes through the booleans of plugins, `Mesh3D` on the GPU, `Material3D`, `RenderWorld3D` with its `MeshInstance3D`, `LightInstance3D`, `DecalInstance3D` and `ReflectionProbeInstance3D` handles, and `Renderer3D`, a source of the frame composer that `graphics3d::Graphics3DPlugin` runs and provides as a source-only service, which culls, lights, sorts and draws the views of render worlds. |
| `3d/navigation` | `SourceGeometry3D`, `NavMeshSettings3D`, `NavMesh3D` with its queries, obstacles, links and rebuilds of tiles, `NavQueryFilter3D`, `NavObstacle3D`, `NavLink3D`, `NavRayHit3D`, `Crowd3D`, `SteeringAgent3D`, `Wanderer3D`, `NavVolume3D` and `VolumeSearch3D`, on Recast and Detour, whose headers only the private parts of the folder include: `TileBaker`, `TileAssembler`, `TileGrid`, `TileIndex`, `NavMeshFile` of the `.navmesh` format, `LayerCodec`, `RandomPoints` and `AreaFilter`. |
| `3d/particles` | `Emitter3D` with its `EmitterConfig3D`, which simulates and draws particles as a part of a `RenderWorld3D`, `Effect3D`, the content of a `.particles3d` file, `System3D`, the emitters of one effect, `Trail3D`, `MeshShape3D`, the places of a mesh that particles leave from, `HeightField3D`, the ground they fall on, and `Particles3DPlugin`, which makes them and holds the modules of plugins. |
| `3d/nodes` | The retained tree of 3D nodes: `NodeTree3D` with its contiguous arrays of transforms, its updates of the changed subtrees on the job system, the `Node3D` handles that watch it, `NodeProperties3D` and `Inheritance3D`, the parts of its parent that a node takes. |
| `3d/procedural` | `DistanceField3D` with its shapes and edits, `SurfaceExtraction3D`, which turns its surface into triangles, `VoxelVolume3D`, a world of blocks in chunks, with `VoxelMesher3D`, which builds their meshes, `Erosion3D`, which wears heights by rain and slides, `SurfaceScatter3D`, which spreads things over a mesh or a grid of heights, `WaveFunctionCollapse3D`, which fills a `TileGrid3D` with tiles that turn, and `Geometry3D`, the plain triangles that every generator returns and that `MeshData3D::fromGeometry` takes. The graphs of `KHR_texture_procedurals` that compute the textures of glTF files. |
| `3d/spatial` | The spatial structures `HashGrid3D`, `Octree`, `AabbTree3D`, `Bvh` and `KdTree3D` with the `SpatialRayHit3D` of their ray casts, the `MeshBvh` of the triangles of a mesh, `BvhNodes`, the nodes and walks that the hierarchies share, and `GridRay`, the walk of the cells of a grid of boxes. |

The Lua layer lives in `engine/lua/`. Its public toolkit of bindings, with `lua::Application`, `lua::Module` and `lua::ScriptPlugin`, lives in `engine/lua/include/haylen/lua/`, and the projects that extend the engine use it. The sources of its headers sit in `engine/lua/src/toolkit/`, one for each header, next to the private helpers of every binding, and `engine/lua/src/runtime/` holds only the runtime of the scripts of an app: its environment, its autoloads, its jobs, the owners of what scripts register, its settings and its errors. The folders of the layer mirror the contexts of `engine/src/`, so the binding of a module sits in the folder of its context, such as `engine/lua/src/2d/physics/Physics2DBinding.cpp`, in the namespace `haylen::lua::<context>`, such as `haylen::lua::physics2d::Physics2DBinding`. Plugins that apps or other folders reach have public headers in the folder of their subsystem, such as `engine/include/haylen/audio/AudioPlugin.hpp`. The other plugins keep their headers in the folder and namespace of their subsystem, such as `engine/src/timers/TimersPlugin.hpp` in `haylen::timers`, and offer what C++ reaches through a class of their context, such as `ui::Ui`, which the plugin `ui::UiPlugin` of `engine/src/ui/` provides as a source-only service.

The folders of `engine/lua/src/` that are no context hold the parts of Lua alone:

- `runtime/` holds the implementation of the binding toolkit and the runtime of the scripts of an app. `Environment` routes `require` to the `source/` folder of the package and to the `source/` folders of its plugins. `ScriptedScene` and `ScriptedLoadingView` stand behind Lua scenes and loading views, and `Task` runs the cancellable coroutines of load hooks and `haylen.spawn`. `Owners` ties listeners, tasks and GUIs to their owner. The folder also holds `Autoloads`, `Jobs` with the binding of `haylen.jobs`, and `Config`, the `lua` section of `haylen.json`.
- `modules/` holds the Lua modules that install each `haylen.<module>`, in the namespace `haylen::lua::modules`, such as `Physics2DModule`.
- `debug/`, `development/` and `plugins/` hold the debugger, the execution budget and the reload of modules.
- `player/` holds `ApplicationFactory.cpp`, the Lua player, which defines `core::Application::create` and `core::Application::configureProcess` for every Lua app.

The Lua parts of the contexts sit in the folders of their contexts:

- `core/` holds the Lua sides of signals and tween tracks.
- `animation/` holds `AnimationEvents`, the event tables of the animation objects of both dimensions, and the binding of `haylen.animation` with the state graphs, whose targets the bindings of each dimension add.
- `ui/` holds the Lua sides of the item and page sources of collections and of the screens of the navigation.
- `2d/navigation/`, `2d/physics/` and `2d/spatial/` hold the Lua sides of the agents, graphs and grids of navigation, of the handles and owners of physics and of the spatial indexes.
- `content/` holds the source of packs that a Lua app gives the content manager and the compiler of the Lua modules of releases.
- `platform/native/` holds `NativeCallbacks`, the Lua functions behind the native callbacks of the app.

### The platform folders

Two folders hold the boundary with the operating system. The folder `engine/src/platform/` holds the platform context of the core, which every engine reaches, and the folder `engine/src/runtime/` holds the runtime of the platforms, which starts the process and plays its apps. These classes are shared by every platform.

| Class | Folder | What it does |
| --- | --- | --- |
| `ServiceWindow` | `runtime/` | The `platform::Window` of every engine, which reaches the window through `haylen.platform.Window` and the other services of the platform and serves every platform layer of the engine and every port, as [the platform boundary](#the-platform-boundary) describes. |
| `NativeWindow` | `runtime/` | The native handles of the window of the platform layer. |
| `Player` | `runtime/` | Plays packages for the platform layer, with `ReportedState`, what the platform reported last. |
| `LaunchStack` | `platform/` | The apps that launched the app that plays, the latest last, with what each one started with: its launch arguments, its native access, its development session and the colors of the hold that leaves the app it launched. The player pushes the app that launches another and pops it once the launched app ends, and the engine, its plugins and the service window read it through the `core::Engine::Setup` that the player hands them. |
| `BridgeRelay` | `platform/` | Carries the answers and events of native code to the bridge of the running engine and numbers the calls of every bridge, so a restarted app never reuses the id of a call in flight. The `NativeRepliesService` of the process keeps the one relay, which native code reaches through `Process::getCurrent()` and the platform plugin of each engine through the `core::Engine::Setup` that the player hands it. |
| `SystemStateService` | `platform/` | Provides `haylen.platform.SystemState`, the theme, the battery, the power saving mode, the thermal state, the time zone, the languages and the accessibility settings that the platform reports, and hands the memory warnings, the links and the actions of screen readers to the engine through its `MemoryWarning`, `LinkRelay` and `AccessibilityRelay`. The process keeps the one instance, which the runtimes reach through `Process::getCurrent()` and every engine through its `core::Engine::Setup`. |
| `EventQueueService` | `runtime/` | Provides `haylen.platform.EventQueue`, which turns the events that a runtime of a port posts through the contract into the events of the player. |
| `FrameDriverService` | `runtime/` | Provides `haylen.platform.FrameDriver`, the driver of the engine that decides which refreshes of the display play a frame by the frame rate of the app, as [the frame driver](#the-frame-driver) describes. The plugin of the runtime provides it, so a plugin of the process wraps it. |
| `EmbeddingService` | `runtime/` | Provides `haylen.core.Embedding`, which the kernel of every process holds from its start: it runs the launch phases, creates the player for the command line, starts, plays, pauses and ends its apps and the process, and reports to its listeners when an app starts, fails to start, stops or finishes a frame, which the runtime of a port drives the player through alone. |
| `SystemVideoDecodersService`, `VideoReaderService`, `NativeVideoDecoder` | `platform/` | Provide `haylen.platform.SystemVideoDecoders` and `haylen.platform.VideoReader` for the decoders of the platforms of the engine, which `haylen.graphics.VideoDecoders` of the `video` plugin opens every file through that no decoder of a plugin recognizes, which implement `NativeVideoDecoder` and read the file that the video lends them through `io::ContractPackageReader`. |
| `AccessibilityRelay` | `platform/` | Carries the actions of screen readers, which the system state service keeps and hands it. |
| `AccessibilityService` and `AccessibilityElements` | `runtime/` and `platform/` | Provide `haylen.platform.Accessibility` for the screen readers of the platforms of the engine. `AccessibilityElements` keeps the elements of the updates of the contract, each in the content of its parent, tells the platform which ones changed and which ones left, and places an element on the screen through its ancestors when a screen reader asks from any thread, so a window that moves changes only itself. |
| `ScreenRelay` | `platform/` | Keeps the screen of a plugin that shows, carries the ends of screens and numbers the screens of the process. The `NativeRepliesService` of the process keeps the one relay. |
| `ProvidedDisplays` | `platform/` | Keeps the displays that plugins provide for the whole process and hands the `Displays` of the running engine what changed in them and their input. The process keeps the one list, which native code reaches through `Process::getCurrent()` and every engine through its `core::Engine::Setup`. |
| `ConsoleRelay` | `platform/` | Carries the lines of the developer console that come from the development server or the web page, and the requests of the terminal for its commands. The process keeps the one relay, which the page and the development connection reach and the debug plugin of each engine takes through its `core::Engine::Setup`. |
| `CrashGuard` and `CrashReportsService` | `runtime/` | Capture the native crashes of the process into a report that the next start reads, on the systems whose crashes the engine catches, and provide `haylen.platform.CrashReports` through the plugin of the runtime. |
| `RuntimePlugin` | `runtime/` | The plugin of the process `haylen.platform.<runtime>`, through which the runtime of each platform provides the `haylen.platform` services of the capabilities it has, which must hold the system, the folders of user data and the displays, while a capability that a platform lacks has no provider and its client answers `unsupported`. As the provider of `haylen.platform.System`, it follows the system through its observers from the launch phase `haylen.launch.platform` until the process stops. |
| `SystemObserver` | `runtime/` | Follows one report of the system, such as the battery, the theme or the languages, and reports it through `haylen.platform.SystemState`. Each platform has one observer for each report it gives, named after the public type of the report with the name of the platform in front, such as `linux::Battery`, which the plugin of the runtime keeps for the process, asks to `observe` in the launch phase `haylen.launch.platform` and asks to `stop` when the process ends. The observer keeps what it hears the system through in its own members and hands itself to the callbacks of the system. |
| `DevelopmentSession` and `DevelopmentConnection` | `platform/` | Hold the state of [development](#development-and-hot-reload), with the `DevelopmentSession::Extension` that the runtime of the scripts brings. |
| `NativeOverlays` | `platform/` | The edges that native views of plugins reserve and the covers of the app. |
| `native/` | `platform/` and `runtime/` | The native libraries and callbacks of `haylen.native`: `NativeLibraries`, which the process keeps with the libraries that the app loaded and those that it links, which `AppNativeLibraries::add` of the executable adds as the process starts, and with the callbacks that native code may still call, `NativeSignature` and `NativeCallback`, whose calls reach the `NativeCallback::Receiver` of the app that made it on the frame thread. |
| `headless/` | `runtime/` | The headless platform: `headless::Device`, which installs the services of the platform, `headless::WindowService`, whose window draws through the null GPU device, the `headless::CrashReports` that keep the report file and the context for the tests, and the headless player. |

Each platform has a folder of its own in `engine/src/runtime/`, whose classes live in the namespace `haylen::platform::<folder>`. These are its main classes, and each folder holds more classes for the details of its platform, such as text input, gamepads and desktop windows.

| Folder | Main classes |
| --- | --- |
| `apple/` | `Services.mm`. `apple::System` and `apple::Theme`, with what the device is and how it looks. The observers `apple::Network`, `apple::Battery`, `apple::PowerSaving`, `apple::ThermalState`, `apple::TimeZone`, `apple::AccessibilitySettings`, `apple::Languages` and `apple::Memory`, which follow the system through the notifications of Foundation, UIKit and AppKit, IOKit, the path monitor of Network and the memory pressure of Dispatch, with `apple::Notifications`, which holds the notifications that one observer hears until it stops. `apple::VideoDecoder` with `HaylenVideoLoader`, which decode videos with AVFoundation. `apple::Accessibility`, whose `HaylenAccessibilityView` with its `HaylenAccessibilityElement` objects serves the elements of the UI to the screen readers of Apple platforms. `apple::Splash`, which keeps the launch screen over the window of iOS, tvOS and Mac Catalyst apps until the splash ends. `apple::Presenter`, which finds the topmost view controller that native UI presents from. `apple::Bridge`, which keeps the handlers that the contexts of plugins add. The native plugin host: `apple::Plugins`, which the application delegates of the SDL platform layer hand the events of the app, the plugin contexts with the `HaylenRequirements` that check the project of the app, the overlay of each plugin in the `HaylenOverlayLayer` that `apple::Plugins` keeps, the streams `HaylenVideoStream` and `HaylenAudioStream`, and the screens of `apple::Screens` with `HaylenScreen`, its container `HaylenScreenController` and `HaylenScreenSceneDelegate`, the scenes of screen windows. They stand behind the public headers of `haylen/platform/apple/`, one for each class or protocol, such as `HaylenPluginContext.h` and `HaylenRequirements.h`, which `HaylenPlugin.h` imports with the protocol of plugins. `apple::BackgroundAudio` reads the mode `audio` of `UIBackgroundModes` and runs the frames of an app that plays in the background. |
| `android/` | The [Android runtime](#the-android-runtime) with `android::Runtime`, `android::WindowService`, `android::Window`, `android::Graphics`, `android::EglContext`, `android::MessageQueue`, `android::FramePacer`, `android::KeyClaims` and `android::InputEvents`. `JniExports.cpp` with the JNI exports of the Java side, and `android::Jni` with the pieces of JNI that every capability shares, the only class that calls into Java. Each capability is an instance that the process keeps and that calls the Java class of its own name: `android::Activity` with what the activity reports and is told, `android::Bridge`, `android::Plugins` and `android::Screens` with the bridge, the plugins and the screens of plugins, `android::AccessibilityTree`, `android::Clipboard`, `android::System`, `android::Network`, `android::Context` with the context of the application, `android::PluginDisplays` with the displays of plugins, `android::AssetPackage`, `android::Gamepads` with the state of the controllers in `android::GamepadStates`, `android::Keys` with the back button and `android::TextInput`. `android::DeviceInfo` and `android::BatteryStatus` read what the device is and reports. `android::GlesVersion` holds the OpenGL ES version that the context asks for. `android::Streams` stands behind the streams of Java plugins. `android::VideoDecoder` decodes videos with MediaExtractor and MediaCodec, with `android::YuvImage`, which turns their pictures into RGBA. |
| `web/` | `Services.cpp`, and `Exports.cpp` with every export that the page calls, which reaches the instance that the process keeps for its capability. `web::Page` with the canvas, the fullscreen, the wake lock, the lock of the pointer, the clipboard, the screens of the browser, the lock of the orientation and the splash of the page, which keeps the calls that the browser gates until it answers them. `web::Editor` with the editor contract, `web::Bridge` with the bridge and the screens of the web parts of plugins, `web::Streams` with their streams and `web::Outputs` with the windows of the outputs. The observers `web::Languages`, `web::TimeZone`, `web::Battery`, `web::Theme`, `web::AccessibilitySettings` and `web::Network`, which derive `web::SystemObserver`, whose `observe` and `stop` ask the `HaylenDevice` of the page to follow their report and to stop, while browsers tell pages nothing about power saving, memory pressure or heat, so the web has no observer of them. `web::VideoDecoder`, which plays videos in video elements of the page, and `web::WebSockets`, which provides `haylen.platform.WebSockets` with the WebSockets of the page. |
| `windows/` | Its services with `windows::System` and `windows::PowerStatus`. The observers `windows::Languages`, `windows::TimeZone`, `windows::Battery`, `windows::PowerSaving`, `windows::Theme`, `windows::AccessibilitySettings`, `windows::Network` and `windows::Memory`, which follow the system through the messages that Windows sends to every top-level window, the network list manager and the memory resource notifications, with `windows::Messages`, the hidden window through which they hear those messages from the launch of the process. `windows::VideoDecoder` with `windows::PackageStream`, which decode videos with Media Foundation. |
| `linux/` | Its services with `linux::System` and `linux::SystemReader`, which reads the files of the system. `linux::Glib`, the capability that loads GIO at run time and runs its main context in every frame. The observers `linux::Languages`, `linux::TimeZone`, `linux::Battery`, `linux::PowerSaving`, `linux::Theme`, `linux::AccessibilitySettings`, `linux::Network` and `linux::Memory`, which follow the system through the environment, the monitors of GIO, UPower, the settings portal and the status of the accessibility bus, with the readers `linux::BatteryReader`, `linux::LanguagesReader` and `linux::TimeZoneReader`, and `linux::Signal` and `linux::SessionBus`, through which they hear GIO. `linux::X11Desktop`, the desktop window of an X11 session. |
| `posix/` | What Apple platforms, Linux and Android share of POSIX: `posix::SignalHandlers` with the signals of native crashes. The `LibraryLoader` of `dlopen` sits in `engine/src/platform/native/posix/`. |

The portable code never asks which system it compiles for. CMake picks the code of the system of the build by its system interface, `posix`, `windows` or `web`, from the folders of the same names of a context. Examples are `content/posix/StoreFile.cpp` with the files of the content store and `localization/windows/LocalTime.cpp` with the local time. A platform that lacks a capability takes the code of the folders `unavailable`, such as `native/unavailable/LibraryLoader.cpp`, which loads only the libraries linked into the app. A port names its system interface in `SYSTEM_API`, as the [guide of ports](../platform/ports.md) describes.

The classes `windows::PowerStatus`, `linux::SystemReader`, `linux::BatteryReader`, `linux::LanguagesReader`, `linux::TimeZoneReader`, `linux::WaylandInputRegion`, `android::DeviceInfo`, `android::BatteryStatus`, `android::FramePacer`, `android::GamepadStates`, `android::GlesVersion`, `android::KeyClaims` and `android::YuvImage` call nothing of their system, so they compile on every platform into `haylen-system-readers` and every host tests them.

### The other folders

- **The content tool.** The tool `haylen-content` lives in `engine/tools/content/`, in the namespace `haylen::tools::content`. `ContentTool` is its command line, `KeyStore` the key folder of an app, and `SecureRandom` reads the random generator of the system. `ReleaseInspector` inspects, verifies and compares releases, and `ChannelPublisher` publishes content to update channels and compacts publication trees. The library `haylen-content-tool` holds them for the tool and the tests, on top of `haylen-content-writer`. Only desktop hosts build it, since releases are built there.
- **The model tool.** The tool `haylen-model` lives in `engine/tools/model/`, in the namespace `haylen::tools::model`. `ModelTool` is its command line, `TextureEncoder` encodes images into KTX2 textures through `TextureLevels`, the mip levels of their linear light, `BasisEncoder`, `AstcEncoder` and `BcEncoder`, which run on the threads of `EncoderThreads`, and the `graphics::KtxWriter` of the engine, with `ExrConverter` reading OpenEXR images, `ModelPreparer` welds, orders, quantizes and compresses the meshes of a glTF file with meshoptimizer and adds their levels of detail, tangents and coordinates for lightmaps, `ClipPreparer` cuts, thins and pins its animations, `ImagePreparer` encodes the images inside it through `TextureEncoder`, `ModelMetadata` keeps its source and license, `GltfRepacker` writes the file again from the decoded document with the accessors and images that the preparation replaced, `MeshRepacker` writes the meshes that the tool changed into it, `OutputFile` puts each written file in place at once, `BooleanBaker` joins, cuts or intersects the meshes of two nodes, `CollisionBaker` and `FractureBaker` bake the convex hulls of colliders and the pieces of breakable nodes into glTF files through `GltfFileWriter`, `VertexAnimationBaker` bakes the clips of a glTF file into a vertex animation, and `ImpostorBaker` bakes a glTF file into its impostor, whose `ImpostorViews` place the views, whose `ImpostorRasterizer` draws each one from the `ImpostorModel` on the CPU and whose `ImpostorFile` writes them as a GLB file. The library `haylen-model-tool` holds them for the tool and the tests. Only desktop hosts build it, since apps are prepared there. Both tools read their command lines through `CommandLine` of `engine/tools/common/`.
- **GPU devices.** The folder `engine/src/gpu/` holds `gpu::Devices` and one folder per graphics API, such as `vulkan/`, which [the render hardware interface](#the-render-hardware-interface) describes.
- **Shaders.** The folder `engine/shaders/` holds the sources in the [Haylen shader language](../graphics/shaders.md), compiled at build time: the programs of 2D in `2d/`, those of 3D in `3d/`, the programs that every renderer shares at its top, and the shader library in `include/haylen/` that app shaders include too.
- **Native projects.** The folder `engine/platform/` holds the Gradle project of the Android libraries and the `PrivacyInfo.xcprivacy` of the engine with the Swift helpers of the bridge for Apple platforms. It also holds the web shell with the splash `haylen-splash.css` and `haylen-splash.js` that every page shows, the engine side `haylen-runtime.js` and the page side `haylen-page.js` of the runtime, the worker `haylen-worker.js` of its Worker mode, the audio worklet and the worker of the content store. Its Android module `haylen` hosts apps in `HaylenActivity`, a GameActivity of the AndroidX games libraries, next to `HaylenLinkActivity` for links, the provider that starts plugins and the plugin host with its overlays and requirements. Its module `haylen-plugin-api` holds the faces that plugins compile against, and its modules `haylen-links`, `haylen-coroutines` and `haylen-wear` bring the link activity, the suspending handlers and the ambient mode of watches to the apps that want them.
- **The rest.** The folders `engine/cmake/`, `engine/tests/`, `engine/lua/tests/` and `engine/bench/` hold the CMake modules, the tests of the core, the tests that run Lua and the benchmarks. The tests of the core build into `haylen-tests`, which links no Lua, and the tests that run Lua build into `haylen-lua-tests`.

### Dependencies

Every dependency is pinned with a SHA-256 hash in `engine/cmake/haylen-dependencies.cmake`. The engine declares nlohmann/json before Varn, so both share one copy. Varn brings Lua, libuv, Poco, OpenSSL, libzip and zlib, which the engine reuses. The engine adds SDL, which the SDL platform layer uses, Box2D, miniaudio, zstd, libwebp, Monocypher, stb, the core of msdfgen, HarfBuzz, SheenBidi, libunibreak, PCRE2, the Thai model of BudouX and, for the tests, GoogleTest.

Each of these libraries has one owner, the folder whose files include its headers, and the rest of the engine reaches it through the classes of that folder, so a new version of a library changes one folder:

| Library | Owner |
| --- | --- |
| Box2D | `engine/src/2d/physics/box2d/` |
| Clipper2 | `engine/src/math/Clipper2.hpp` |
| HarfBuzz, SheenBidi, libunibreak, PCRE2 and msdfgen | `engine/src/text/` |
| Jolt Physics | `engine/src/3d/physics/jolt/` |
| libwebp, NanoSVG and `stb_image` | `engine/src/graphics/` |
| Manifold | `engine/src/3d/procedural/manifold/` |
| miniaudio and `stb_vorbis` | `engine/src/audio/` |
| Monocypher | `engine/src/content/crypto/` |
| SDL | `engine/src/runtime/sdl/` |

The tests and the tools may include a library that they check or build with. The compression libraries zstd and zlib, meshoptimizer and the number reader fast_float have no owner, since each reader of a format that needs them calls them directly.

## Plugins

Every subsystem of the engine is a plugin of the plugin contract, which the [plugins guide](plugins.md) explains: its definition, the plugin set, the services, the stages of the frame, the two scopes and the launch phases of the process. A plugin wires its subsystem into the engine, while the subsystem itself stays in its own context folder. The contract knows nothing of Lua, and the [Lua modules](#lua-modules) of a plugin install apart from it.

The class `plugins::BuiltInPlugins` in `engine/src/plugins/BuiltInPlugins.cpp` adds the built-in plugins to the plugin set of each engine in the order they depend on each other. They use exactly the contract that other plugins use, and each one provides the source-only service of its class, which `Engine::getService` finds. Then the engine lets its `core::Application` change the set in `Application::configurePlugins`, so the plugins of the app start after the plugins of the engine, besides one that provides a service that a built-in plugin requires, which starts right before that plugin.

Each plugin lives in the folder and namespace of the subsystem that it wires in, such as `audio::AudioPlugin` in `engine/src/audio/`, and the folder `plugins` holds only the plugin set. A plugin that only its own folder reaches keeps its header there, such as `viewport::ViewportPlugin` in `engine/src/viewport/`, and a plugin that other folders or apps reach has a public header, such as `audio::AudioPlugin`, or provides a class of its context as its service, such as `ui::UiPlugin`, whose `ui::Ui` the other folders reach. Other folders reach a plugin through its service, never through the private header of its folder. The test `PluginBoundaryTest` of `tools/tests/repository/test_plugin_boundary.py` fails on a file of a subsystem that includes a header of that folder and on a file that includes the private header of a plugin of another folder, besides the places that add plugins to a set and the engine, which hands the events of the player to the input plugin.

| Plugin | Duties |
| --- | --- |
| `viewport` | Maps the design space of the app onto its window by the scaling and design size of the app, the shape and orientation of the window and the safe area of `haylen.platform.SafeArea`, at the start of every frame in `haylen.stage.platform` and at once when the scaling, the design size, the safe area simulation or the window attachment changes. It provides the mapping as the source-only service `graphics::Viewport` and as `haylen.viewport.Viewport` of the contract, shows the turn screen of `haylen.platform.TurnScreen` while a window of the other shape fills the screen and publishes `Engine::WindowSafeAreaChanged`. It starts first, so every other plugin starts with the mapping of the window. |
| `storage` | Loads the preferences and the resume store on start, provides the services `haylen.storage.Preferences`, `haylen.storage.SettingsSections`, `haylen.storage.ResumeStore` and `haylen.storage.SaveBackends`, and queues the writes of the preferences and of the resume store on suspend and stop, under a hold of `haylen.platform.BackgroundHolds`. |
| `input` | Owns the input of the player, `input::PlayerInput`, which the engine hands every event of the window and ends at the end of every frame, so a plugin that replaces the input provides it in its place, `input::Input` with the listeners of the input, `input::ActionMaps`, `input::VirtualInput`, `input::PointerEmulation`, `input::AppTextField`, `input::GamepadMotion` and `input::Gamepads`, which places the gamepads of the platform and the virtual ones at the indices of the app and runs their rumbles, which it provides as those source-only services, with the users of the action maps, and the devices that plugins add, the virtual gamepads, the filters that hear input before the rest of the app, the recognizers of gestures, the sets of glyphs, the mappings of the labels of gamepads, the triggers and the sources of actions and the users, which it provides as `haylen.input.Devices`, `haylen.input.VirtualGamepads`, `haylen.input.Filters`, `haylen.input.Recognizers`, `haylen.input.GlyphSets`, `haylen.input.GamepadMappings`, `haylen.input.Triggers`, `haylen.input.ActionSources` and `haylen.input.Users` of the contract. It takes every event of the window as it arrives, hands the input of the player to the filters at once, and in `haylen.stage.input`, before the hooks of the other plugins, it hands the input of the player to the listeners, reads the gamepads of `haylen.platform.Gamepads` with the states that the virtual gamepads were written, takes the values that plugins wrote to their devices and reads their sources of actions, updates the actions and the gestures, tells the users of the gamepads that left or came back and asks for the frames of an app that redraws on change while something is held. It lets go of what is held and stops the rumbles of every gamepad when the window loses the focus or the app leaves the foreground, before the app hears it. |
| `input.gestures` | Recognizes the taps, double taps, long presses, swipes and pinches of the engine with `input::GestureRecognizer`, which it provides as that source-only service, through the same recognizers of `input::Input` that plugins add theirs to, so an app that removes it lets a plugin recognize those gestures in its place. |
| `timers` | Owns the timers, `core::TimerScheduler`, which it provides as that source-only service and as `haylen.timers.Timers` of the contract, which every timer of `haylen.timer` goes through. It counts the time of every frame in `haylen.stage.platform` and fires the timers first in `haylen.stage.update`, so it starts first. |
| `tweens` | Owns the tweens, `core::TweenManager`, and the easing curves, interpolators and motions that apps and plugins add by name, `core::EasingRegistry`, `core::InterpolatorRegistry` and `core::MotionRegistry`, which it provides as those source-only services and as `haylen.tweens.Tweens`, `haylen.tweens.Easings`, `haylen.tweens.Interpolators` and `haylen.tweens.Motions` of the contract, which every tween of `haylen.tween` goes through. It follows the reduced motion of the system and asks for the frames of the tweens that play in `haylen.stage.platform`, and advances the tweens in `haylen.stage.fixedUpdate` and `haylen.stage.update` right after the timers. |
| `graphics` | Adds the asset types `texture`, `image`, `colorLut`, `shader`, `vectorImage` and `video`, whose typed loads hand out a `graphics::Texture`, a `std::shared_ptr<graphics::Image>`, a `graphics::Texture`, a `graphics::Shader`, a `graphics::VectorImage` and a `std::shared_ptr<graphics::VideoFile>`. Provides `graphics::ExternalTextures`, where the videos and the video streams that the app holds add their external textures with an owner, and uploads the newest frame of each one at the start of every frame. |
| `graphics2d` | Runs the 2D renderer and provides it as the source-only service `graphics2d::Renderer2D`, which `engine.getService<graphics2d::Renderer2D>()` finds, adds it to the frame composer as a source of every frame and gives the composer the canvas of the screen. It starts right after the timers and the tweens, so every plugin after it draws in 2D. |
| `graphics3d` | Runs the 3D renderer and provides it as the source-only service `graphics3d::Renderer3D`, which `engine.getService<graphics3d::Renderer3D>()` finds, and adds it to the frame composer as a source of every frame, so the views of 3D take their places among the canvases of 2D. Keeps the render world of each `nodes::World` that asks for one, `Graphics3DPlugin::getRenderWorld`, where the `mesh3d` components of the 3D tree of that world show. Adds the asset type `model3d` of glTF files, which `Graphics3DPlugin::instantiate` places in a tree of 3D nodes, the asset type `lightProfile3d` of IES files, which point lights shine by, the asset type `splats3d` of compressed files of gaussian splats and the asset type `vertexAnimation3d` of the baked clips of crowds. |
| `content` | Starts the content manager with the transport of the service `haylen.content.Transport` of the plugin contract, which the plugin `haylen.content.http` provides over HTTP unless the app chooses another provider. Adds the asset type `json`, whose typed loads hand out a `std::shared_ptr<const core::Json>`, makes the content manager the source of the assets, and starts the content manager, which holds the start of the app while its required content downloads, drives its downloads every frame, and draws the update screen while the app waits. |
| `remoteFiles` | Mounts the file systems of the schemes `http` and `https` in `haylen.io.FileSystems`, whose files `net::RemoteFiles` opens as readers in ranges with a bounded cache in the storage of the app, hooks the stage `haylen.stage.platform` to answer the work that waits for bytes where reads cannot wait, such as on a page, and provides those files as the source-only service `net::RemoteFilesPlugin`, which the remote sounds of `haylen.audio` open with options of their own, as [audio](../audio/audio.md#remote-sounds) describes. |
| `text` | Owns the registry of the effects and icons that rich text markup names, and adds the asset types `font`, `bitmapFont` and `gridFont`, whose typed loads hand out a `std::shared_ptr<text::Font>`, and `fontFamily`, whose typed load hands out a `std::shared_ptr<text::FontFamily>` with its fonts as assets of their files. |
| `animation2d` | Adds the asset types `spriteAtlas2d` and `skeleton2d`, registers the `animator2d` component of 2D nodes with the nodes plugin and reports the events of the animators once the update phase of the nodes ends. |
| `particles2d` | Adds the asset types `particles2d` and `imageShape2d`. |
| `particles3d` | Adds the asset type `particles3d` and the component type `particles3d` of 3D nodes. |
| `audio` | Adds the asset types `sound` and `hrtfSet`. |
| `video` | Opens the videos of the app with the decoder of the platform from the files of the asset `video`, keeps each one current at the start of every frame until it is released, and opens the videos of a file again at the time they show when the assets reload it. |
| `tiled` | Adds the asset types `tiled`, `tiledWorld` and `tiledRules`. |
| `nodes` | Adds the asset type `prefab`, holds the kinds of assets that descriptions name as prefabs, to which the graphics of 3D add the models, and holds the registry of the component types of the nodes of both dimensions, where the types of plugins register, with the `listener2d` of 2D nodes when the app has audio. Makes the `nodes::World` that every scene owns, and the worlds of `NodesPlugin::createWorld`. Builds the prefabs of `NodesPlugin::instantiateAsync` before each update, within the build budget of the frame. Runs the components of the trees of every world that is not paused in the fixed steps, before the scenes update and in the late update, by the process mode of each tree, and then updates each tree on the job system. |
| `navigation2d` | Adds the asset type `navMesh2d`, starts the rebuilds of the tiles of the navigation meshes of 2D that the app holds at the start of every frame, and draws the meshes and the crowds for the debug drawing `navigation2d`. |
| `navigation3d` | Adds the asset type `navMesh3d`, starts the rebuilds of the tiles of the navigation meshes of 3D that the app holds at the start of every frame, and draws the meshes, the volumes and the crowds for the debug drawing `navigation3d`. |
| `terrain3d` | Adds the asset type `terrain3d` for `.terrain3d` files and the component type `terrain3d`, which draws a terrain or the tiles of a large world at a node with the detail that the views need and keeps its colliders in the physics world of the tree. |
| `localization` | Adds the asset type `catalog`, whose typed loads hand out a `std::shared_ptr<localization::LanguageFile>`, and loads the language files of a folder as those assets. Loads the languages of `haylen.json` on start, follows the languages of the system at the start of every frame and publishes `languageChanged`, asks the sources of texts of plugins for every language that shows, and in development adds the texts of a changed language file again as it reloads and the new language files of a loaded folder. It provides the catalog as the source-only service `localization::Catalog` and as `haylen.localization.Catalogs`, `haylen.localization.CatalogSources` and `haylen.localization.PluralRules` of the contract. |
| `conversation` | Adds the asset type `conversation`, and provides the walks of `haylen.conversation.Conversations` and the extensions of conversations as the source-only service `conversation::Extensions` and as `haylen.conversation.Functions` and `haylen.conversation.StepTypes` of the contract. |
| `debug` | Draws the compact statistics with the renderer, which F3 cycles by default, and shows the windows of the debug tools, the statistics, the inspector and the windows that `DebugPlugin::addWindow` and the registry `haylen.debug.Windows` of the plugin contract add, as GUIs of the theme `debug` in the debug layer of the UI. It runs the debug drawings over every canvas through a canvas overlay of the renderer, which F4 switches by default. It samples monitors and publishes object events. Plugins add drawings through the registry `haylen.debug.Drawings` of the plugin contract, whose drawers draw into a `haylen.debug.DebugDraw`, the debug drawing of the open canvas or view that knows no dimension, with lines, polylines, outlines, circles, rings and arcs in its own coordinates, as the `physics2d` plugin does for its worlds. A renderer implements `debug::DebugDrawProvider` for what it draws into, such as `graphics2d::DebugDraw2D` for the canvases of 2D. |
| `net.tools` | Brings the network of a match to the debug tools, the window `Network`, the console command `network` and the root `network` of the inspector, as [the network of a match](../tools/developer-tools.md#the-network-of-a-match) describes. An app without the plugin `net` or `debug` has none of them. |
| `hotReload` | Applies the changes of an app in development, as [development and hot reload](#development-and-hot-reload) describes. |
| `physics2d` | Holds the backends of 2D physics with the built-in `box2d` selected, which the backend of a plugin registers next to and selects in its own `start`, keeps the physics world of each `nodes::World` that asks for one, `Physics2DPlugin::getWorld`, where the `body2d` components of its 2D tree build, and steps the helpers that act on them. |
| `physics3d` | Reads the `physics3d` section of `haylen.json`, holds the backends of 3D physics with the built-in `jolt` selected, which the backend of a plugin registers next to and selects in its own `start`, keeps the physics world of each `nodes::World` that asks for one, `Physics3DPlugin::getWorld`, where the `body3d` and `vehicle3d` components of its 3D tree build, and makes the shapes that Lua asks for, the heavy shapes on the task pool. The backend of Jolt in `engine/src/3d/physics/jolt/` is the only code of the engine that includes the headers of Jolt, whose inline functions use the SIMD instructions Jolt compiles with, and its header `Backend.hpp`, which the plugin includes, holds nothing of Jolt. |
| `ui` | Holds the [layers of the UI](#layers-of-the-ui), and in `haylen.stage.input` hands them the input of the player that arrived since the last frame through its input router. Starts the frame of the UI backend in `haylen.stage.preUpdate`. At the start of the first hook of `haylen.stage.ui` of a frame, before any GUI draws, it lets the collections of mounted GUIs bind their cells and run their binders. It draws mounted GUIs in `haylen.stage.ui`: the GUIs of the scenes of each view into the image of the view, a leaving view in an inert pane that draws before the frame ends, and the GUIs of no scene with the current view, or during an effect that shows both scenes in an inert pane that reaches the screen after the effect. The GUI of a screen of the navigation lays out in the area of a node of another GUI and draws right after it, where the look of its screen moves and fades it during a transition, and the GUIs under the topmost presentation draw in an inert pane that takes no input. In `haylen.stage.update` it hands out the events of the GUIs, moves the transitions of the navigation on and runs the update hooks of the screens that draw, and in `haylen.stage.render` their render hooks. It adds the asset type `theme`. |
| `returnHold` | Leaves an app that another app launched once the person holds one of the gestures of `platform::ReturnHoldGestures` that are on, Escape, play and pause of a TV remote, Menu and Options of a gamepad together, three still fingers or, when the launcher or the app turns it on, the back button of a TV remote, and draws the progress of the hold over the app, as [`haylen.launch`](../lua-api/haylen.md#haylenlaunchpath-options) lists. The launcher picks the gestures in `Engine::Launch::returnHold`, and the launched app decides each one that `input.returnHold` of its `haylen.json` names. The escape that the back button of the platform presses carries `fromBackButton` of `platform::Event`, and no single press ends a launched app. |
| `net` | Delivers the events of WebSockets and TCP sockets in `haylen.stage.preUpdate`. |
| `platform` | Connects the bridge relay of native code to the running app. Adds the external texture of every video stream that the app reaches to the external textures of the graphics plugin while the app runs. |
| `scenes` | Owns the stack of scenes, `core::SceneManager`, which it provides as that source-only service and as `haylen.scenes.Scenes` of the contract, through which the Lua module `haylen.scene` plays every change, with the types of scenes that plugins add by name through `haylen.scenes.SceneTypes` and the transition effects that plugins and scripts add by name through `haylen.scenes.Effects`, and hands the frame its views through `haylen.scenes.Views`. Each scene owns a `nodes::World` from the start of its load until it unloads, with its trees and the subsystems in it, which the plugin pauses while the scene is covered and destroys after its `unload`, as the [lifecycle guide](lifecycle.md#the-world-of-a-scene) explains. The scenes on top take their fixed steps before the hooks of the other built-in plugins and of the scripts, update after them, update once more before their late update, and draw their world and their UI in each view before the plugins draw theirs, and a change asks for frames until it ends. It starts last, so the renderers offered it their transition effects. |
| `embeddedRuntimes` | Runs the [embedded apps](../platform/embedded-apps.md) that the app makes, one frame of each at the start of every frame in `haylen.stage.preUpdate`, which ends in `haylen.stage.endFrame` once the frame of the app rendered it, asks for the frames that they need while one runs, sends them to the background with the app and destroys them as it stops. The engine of an embedded app holds `embeddedHost` instead, which hands it the messages of the app around it in `haylen.stage.platform` and provides its audio output, whose sound plays through a voice of the mixer of that app. |

A Lua app runs as a `lua::Application`, which adds the plugins of the Lua layer after these.

| Plugin | Duties |
| --- | --- |
| `script` | The `lua::ScriptPlugin`. It creates the Lua runtime of Varn on the scheduler of the job system, prepares the Lua state, installs every Lua module and takes the modules that reach native code out of the state of an app without native access. It runs the autoloads of the app and resumes the Lua jobs of `haylen.jobs` within the budget of the frame during `update`, writes the warnings of Lua to the log, gives the statistics the memory of the Lua state and closes the Lua state once the engine lets go of it. |
| `executionBudget` | Gives the code that stops an app in development or an embedded app the whole execution budget, which the script plugin gives the Lua state from before the code of the app runs until the state closed. |
| `debugger` | Lets the Lua debugger of the development session follow the Lua state of the app and hands it the requests of its editor at the start of every frame, as [the debugger](#the-debugger) describes. |

### Lua modules

A Lua module derives from `haylen::lua::Module` in `haylen/lua/Module.hpp`, returns the name that Lua requires it by from `getName`, such as `haylen.ui`, and the id of the plugin whose subsystem it gives to scripts from `getPlugin`, such as `haylen.ui`, or `haylen.lua` for a module that needs no plugin besides the Lua layer, and installs itself into the Lua state in `install(core::Engine&, lua_State*)`, usually with `lua::Binding::preload`, which adds it to `package.preload` through the Varn runtime. Its `stop` lets go of the Lua values that it keeps when the app stops. The script plugin keeps its modules in a `lua::Modules`, and `lua::modules::BuiltInModules` registers the modules of the engine in the order they depend on each other. The script plugin installs them in that order once every plugin of the engine started, so a module reaches the plugin of its subsystem, and it installs only the modules whose plugin the plugin set holds, so `require` of the module of a plugin that the app removes raises an error that names the plugin. `ScriptPlugin::addModule` adds the module of a project that extends the engine after them, and installs it at once when the Lua state already runs.

Every Lua module of the engine has exactly one module class, named after it in `lua::modules`, such as `TimerModule` for `haylen.timer`, `Lighting2DModule` for `haylen.lighting2d` and `CoreModule` for the root module `haylen`. Most of them only install their binding, and these do more.

| Module | Lua module | Other duties |
| --- | --- | --- |
| `AssetsModule` | `haylen.assets` | Keeps how the assets of every type reach Lua, which the other modules add with `AssetsModule::addPusher<T>` for the value that the typed loads of the type hand out, pushes textures, images, fonts, shaders, vector images and JSON itself, and hands out the assets of the asset types that scripts add as an `Asset`, whose Lua values it lets go of when the app stops. |
| `Animation2DModule`, `Particles2DModule`, `Particles3DModule`, `AudioModule`, `TiledModule`, `NodesModule`, `ConversationModule`, `Navigation2DModule`, `Navigation3DModule`, `Terrain3DModule` | `haylen.animation2d`, `haylen.particles2d`, `haylen.particles3d`, `haylen.audio`, `haylen.tiled`, `haylen.nodes`, `haylen.conversation`, `haylen.navigation2d`, `haylen.navigation3d`, `haylen.terrain3d` | Add how the assets of their plugins reach Lua. |
| `HotReloadModule` | `haylen.hotReload` | Gives the hot reload plugin the Lua state, whose `require` its module graph replaces in development. |
| `UiModule` | `haylen.ui` | Hands the events of the GUIs to the handlers of their nodes after every listener of the GUI, and lets go of what Lua keeps of a GUI once it unmounted. |
| `NativeModule` | `haylen.native` | Gives `ffi.C` the symbols of the libraries linked into the app, keeps the Lua functions of the native callbacks of the app and drops them when it stops. |

### Adding a plugin

A project adds a plugin of its own to the plugin set in `Application::configurePlugins`, before any plugin starts, and its plugins start after the plugins of the engine, or after the plugins that provide what they require. An application that delegates to a `lua::Application` calls its `configurePlugins` first, which adds the plugins of the Lua layer, and adds the Lua module of its plugin with `ScriptPlugin::addModule` in `start` before it delegates, so the module installs before `source/main.lua` runs.

```cpp
class App final : public haylen::core::Application {
  public:
    void configurePlugins(haylen::core::PluginSet& set) override {
        set.add(std::make_unique<ScorePlugin>());
    }
};
```

Code finds a plugin by the source-only service of its class in two ways:

- `engine.getService<ScorePlugin>()` throws `std::logic_error` when no plugin provides it.
- `engine.findService<ScorePlugin>()` returns a null pointer when no plugin provides it.

A Lua binding reaches the engine of its state through `lua::Runtime::getEngine(L)`, and finds a plugin from there. Plugins talk to each other only through their services, never through the internals of another plugin. The [Lua guide](lua.md#extending-the-engine-from-c) shows a complete plugin with a Lua module of its own, and the [plugins guide](plugins.md) shows plugins of C, wrappers, the replacement of a built-in and the plugins of the process.

### Layers of the UI

The `ui` plugin draws and hears the interface as a stack of layers, `ui::LayerStack` in `haylen/ui/layers/LayerStack.hpp`. A layer derives from `ui::Layer` in `haylen/ui/layers/Layer.hpp`:

- `getOrder` places it in the stack. The GUIs of the app make one layer at `Layer::kGuiOrder`, which is `0`, `ui::GuiLayer` of `haylen/ui/layers/GuiLayer.hpp`, which hit tests the `ui::DisplayList` of every GUI and runs the `ui::GestureArena` of every pointer, as [pointer and gestures](../ui/pointer.md) describes. The GUIs of the debug tools make the debug layer at `Layer::kDebugOrder`, the top: `ui::DebugLayer`, whose windows and surfaces the UI plugin draws above the GUIs of the app, the surfaces, such as the pick on the screen, in a pane over the safe area under the windows, and which hands them the pointer over them and the keys while one of them holds the focus. A negative order puts a layer under the GUIs and a positive one over them, and layers of the same order keep the order they were added in.
- `hitTest` tells whether a point of UI space lies on the layer, and the default `handlePointer` takes a pointer event exactly there.
- `handlePointer`, `handleKey`, `handleText` and `handleAction` hear a `ui::PointerEvent`, a `ui::KeyEvent`, a `ui::TextEvent` and a `ui::ActionEvent` of `haylen/ui/input/` and return whether the layer took them. A pointer event carries the device, the position in UI units and in pixels of the framebuffer, the button, the wheel, and the pressure, tilt, rotation and hover of a pen.
- `isUsingPointer(held)` and `isUsingKeyboard(held)` answer whether the layer uses the mouse or the keyboard, where `held` tells whether the layer holds the press of the mouse or covers it, or holds a key. By default the layer uses what `held` says.
- `isUsingWheel(held)` answers whether the layer uses the wheel of the mouse, which cameras then leave alone. By default it is the answer of `isUsingPointer(held)`, and a layer that hears the mouse and never scrolls answers `false`.
- `isUsingPress(down)` answers once, right after the layer took the press of a finger, whether the finger landed on the UI. The finger keeps that answer until it lifts and in the frame in which it lifts. By default every finger that the layer takes is the UI's, and the GUIs leave a finger on a play area to the app.
- `draw` paints the layer into the `ui::DrawList` of `Layer::DrawContext` with a `ui::Painter`, in UI units over the display, from the bottom of the stack to the top, after the GUIs laid out. The stack replays the list in a pane of the layer, so what a layer paints stacks with the GUIs and reaches every place the GUIs reach, such as the overlays over [native views](../ui/native-views.md#content-over-a-view). `isAnimating` keeps the frames coming while the layer moves by itself, and `describeAccessibility` adds its elements to the tree of screen readers.

The internal `ui::GuiHost` of the UI plugin holds the mounted GUIs and draws them in every view of a frame: the GUIs of the scenes of the view and of no scene in layer order, the screens of the navigation where their transitions place them, the presentations over their backdrops and surfaces, the anchored GUIs, the messages and the GUIs of the debug tools on top. Then it draws every layer of the stack from the bottom.

`Ui::addLayer(layer, lifetime)` adds a layer once the UI started, and the layer leaves the stack when the lifetime of its owner ends or `Ui::removeLayer` removes it. The `ui::InputRouter` of `Ui::getInputRouter` queues the events of the platform that `Ui::event` receives and hands them to the layers in `haylen.stage.input`, from the top, as [the UI guide](../ui/ui.md#layers-and-the-input-router) describes, and its `handle(const platform::Event&)` answers whether the UI took an event. `Ui::isUsingPointer()`, `isUsingPointer(touchId)`, `isUsingWheel` and `isUsingKeyboard`, which `ui.usingPointer()`, `ui.usingPointer(id)` and `ui.usingKeyboard()` return, ask the layers through the router, for the mouse of the app, for one finger and for the keyboard.

```cpp
#include <vector>

#include "haylen/2d/graphics/Shape.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/layers/Layer.hpp"
#include "haylen/ui/paint/Painter.hpp"

// A canvas under the GUIs of the app that the person paints on where no control lies, with dots as large as the pressure of a pen.
class PaintLayer final : public haylen::ui::Layer {
  public:
    [[nodiscard]] int getOrder() const noexcept override {
        return -10;
    }
    [[nodiscard]] bool hitTest(haylen::math::Vec2) const override {
        return true;
    }
    bool handlePointer(const haylen::ui::PointerEvent& event) override {
        using Kind = haylen::ui::PointerEvent::Kind;
        if (event.kind == Kind::Down) {
            pressed = true;
        }
        if (event.kind == Kind::Up || event.kind == Kind::Cancel) {
            pressed = false;
        }

        if (pressed) {
            const float pressure = event.device == haylen::ui::PointerEvent::Device::Pen ? event.pressure : 0.5F;
            dots.push_back({.center = event.position, .radius = 1.0F + pressure * 8.0F});
        }
        return true;
    }
    void draw(const DrawContext& context) override {
        haylen::ui::Painter painter(context.list);
        for (const Dot& dot : dots) {
            const haylen::math::Rect2D bounds = haylen::math::Rect2D::fromCenter(dot.center, {dot.radius * 2.0F, dot.radius * 2.0F});
            painter.drawShape({.kind = haylen::graphics2d::Shape::Kind::Ellipse, .bounds = bounds, .color = haylen::math::Color::black()});
        }
    }

  private:
    struct Dot {
        haylen::math::Vec2 center;
        float radius = 0.0F;
    };

    std::vector<Dot> dots;
    bool pressed = false;
};

void PaintPlugin::start(haylen::core::Engine& engine) {
    engine.getService<haylen::ui::Ui>().addLayer(std::make_shared<PaintLayer>(), getLifetime());
}
```

## The platform boundary

The portable engine holds no host object between it and the platform. It reaches the platform through the services of the plugin contract that the runtime of each platform installs, through the `core::Engine::Setup` that the player hands each engine and through the `gpu::Device` that the player starts on the window.

| Part of the setup | What it gives the engine |
| --- | --- |
| `kernel` | The `core::Kernel` of the process, whose services, such as `haylen.platform.Window`, `haylen.platform.DeviceScreen`, `haylen.platform.Desktop` and `haylen.audio.Output`, the engine and its plugins reach through their clients. A client whose service the platform lacks answers `unsupported` or the value of a platform without the capability. |
| `window` | The public `platform::Window` of the app, which covers the framebuffer size, the DPI scale, fullscreen, the title, the cursor, the mode of the mouse, the on-screen keyboard, quit requests, the orientation, the fold, the status bar, text input, transparency and the modes of desktop windows, and combines the values of the app with the requests that other owners add for the screen, the orientation lock, the status bar, fullscreen, the mouse, the cursor and the frame rate, which plugins of any language add through `haylen.platform.WindowRequests` of the plugin contract. |
| `launches` | The `platform::LaunchStack` of the player, which answers whether another app launched the app that plays, its launch arguments, its native access, its [development session](#development-and-hot-reload) and the colors of the hold that leaves it. |
| `nativeOverlays` | The `platform::NativeOverlays` of the process, with the edges of the screen that native views of plugins reserve, which the engine adds to the safe area, and whether native UI of plugins covers the app, which makes it inactive, halted and muted. |
| `launchReason` | Why the engine of the app started: `window` for its window, or the reason of the hold that started it without one, which `haylen.launchReason()` returns, with `backgroundTask` only for an engine that [background tasks](lifecycle.md#background-tasks) alone hold. |
| `audioDevice` | Whether the `audio::Mixer` of the audio plugin opens a device of the system, which the runtime of the platform allows. A platform whose output the audio library of the engine does not know, such as the page in browsers and the output of a port, provides `haylen.audio.Output` instead. |

Fullscreen, the modes of the mouse and keeping the screen on answer with a `platform::SystemAnswer`, since a browser refuses them without an input of the person, and `platform::System::awaitAnswer` brings the answer to the frame. `Window` takes those calls with an empty callback too, and `ServiceWindow` implements them as the protected `applyFullscreen`, `applyFullscreenTarget`, `applyMouseMode` and `applyKeepScreenOn`, which always receive a callback. The engine reads what changes each frame from the services itself: whether the window takes frames from `haylen.platform.Window`, the safe area and the height of the status bar from `haylen.platform.DeviceScreen` and the limits of a desktop window from `haylen.platform.Desktop`. The development session asks `haylen.platform.Window` for the events of the window and the system while [the debugger](#the-debugger) halts the frame thread, which a web page cannot.

### The service window and the player

The window of every engine is `platform::ServiceWindow` (`engine/src/runtime/ServiceWindow.hpp`), which the target `haylen-portable-runtime` holds for every platform. It is the `platform::Window` that forwards to the services that the runtime of the platform installed, and it asks the launch stack whether a request to quit ends the process or leaves the launched app. The player owns it, the launch stack and the development session, so no platform layer derives a class of its own from them. No folder of `engine/src/platform/` or `engine/src/runtime/` holds a `Host.hpp` or a `NativeHost.hpp`, nor a class that derives from `Host` or `NativeHost`.

Some state belongs to the process and outlives the apps that restart under it. The platform services update it from any thread.

- The reservations and covers of the native views of plugins live in a `NativeOverlays`.
- What the system reported, such as the theme and the battery, lives in the `SystemStateService` of the process, `Process::getSystemState`, which the plugin of the runtime provides as `haylen.platform.SystemState` and the engine reads once per frame, through its revision. The events that a runtime of a port posts through the contract reach the player through the `EventQueueService` of the process, `Process::getEventQueue`, which the plugin of the runtime provides as `haylen.platform.EventQueue`.
- The screen of a plugin that shows lives in the `ScreenRelay`, and the covers of engine parts live in the service `haylen.platform.Covers` of the process.
- The system service reads the `SystemInfo` of the platform once per process.
- Every capability of a platform is an instance that holds its state, which the plugin of the runtime adds with `RuntimePlugin::addCapability` or the process keeps, and the calls of the system without a data pointer reach it through `Process::getCurrent()`, the one root of the process. The platform folders hold no other mutable static, neither a static data member nor a static inside a function, besides the states of `BoundaryGuard`, `CrashGuard` and the crash handlers, which the handlers of fatal signals and realtime threads reach without a lock or the root.

Every process starts in one order, from the entry file of its platform folder: `apple/Main.cpp` with `haylen_main` on Apple platforms, `windows/Main.cpp` with `WinMain`, `linux/Main.cpp` with `main`, `web/Main.cpp` with `main` and `android/JniExports.cpp` with `JNI_OnLoad`. The entry calls `platform::Process::start` (`engine/src/runtime/Process.hpp`) with its runtime, which checks the instructions of the processor and makes the process, a `platform::Process` that holds the kernel, the services of the platform, what the system reported, the events that other threads post, the native views of plugins and the player until the process exits. The process makes the plugin of the runtime, `haylen.platform.sdl`, `android` or `worker`, with the services of the capabilities that the runtime has, such as `haylen.platform.CrashReports`, whose provider installs the handlers of native crashes, and installs the services of the platform. The plugins of the process take the plugin of the runtime first, so a plugin of the engine or of the process reaches each capability through its service, and a capability that the runtime lacks has no provider, whose client answers `unsupported` with the sentence of the [description of the contract](../reference/contract.md). A processor that lacks an instruction ends the process with a sentence that the entry shows the way its platform shows a failure before any window, a message box on Windows and the standard error or the log elsewhere. The runtime then prepares what it needs before the plugins of the process and runs the launch phases at the points of its platform. A port starts the same way through `port::Process::start`, with the plugin `haylen.platform.port`, so its process checks the processor and reports native crashes too. One process lives at a time, so the parts of a runtime that a system calls, such as a JNI function or an observer of the battery, reach it through `Process::getCurrent`, and a second process that starts while one lives throws `std::logic_error`. The Java library of Android keeps what outlives its activities the same way, in the one `HaylenProcess` of the process, which holds the `State` of each class that keeps something for the process, such as the handlers and the waiting events of the bridge, which the internal class `HaylenBridge` keeps for the contexts of plugins, and the screen that `HaylenScreens` shows.

The platform layer hands the command line to `platform::Player` (`engine/src/runtime/Player.hpp`). The player then does these steps:

1. It opens the package named on the command line, or the one bundled with the app, and turns on development mode only for `--dev`.
2. It reads `haylen.json` and calls `Application::create()` and `Application::configure`.
3. It keeps the configuration that the platform layer opens the window with, which `Player::getOpeningConfig` returns.
4. It creates and drives the `Engine`.

The player starts an app for the window of the platform or, without a window, for a hold of the engine of `core::EngineHolds`, which a plugin makes, as [the engine without a window](lifecycle.md#the-engine-without-a-window) describes. The platform reports a window that attaches or detaches with the events `WindowAttached` and `WindowDetached`, which the player keeps for every app that starts after them. The background tasks of the system, which the `core::BackgroundTasks` of the kernel keeps, hold the engine the same way, and the engine follows them through their revision in every frame, as [background tasks](lifecycle.md#background-tasks) describes.

A package that cannot be opened, or a `haylen.json` that fails validation, starts a stand-in application that shows the error on the screen. The process keeps the status that the last app quit with, or `1` when the engine could not start, and a desktop process exits with it. A launched app whose engine could not start leaves to the app that launched it, with its error in the log and on the page, so only the app that runs first closes the window. The SDL platform layer returns it from the entry point on every desktop, since its own application delegate of macOS leaves the run loop of AppKit to SDL.

### The headless platform

The target `haylen-headless-runtime` holds the headless platform, which runs apps through the same `platform::Process`, `platform::Player` and `platform::ServiceWindow` as every other platform, so the tests, `haylen-headless` and the benchmarks play apps the way a device plays them. Its `headless::Device` installs the services of the platform through `Process::Runtime` like every runtime. Its window opens for the reserved graphics API `port` and draws through `gpu::NullDevice`, which checks every call of the engine against the contract of the GPU device and draws nothing. Its apps play without an audio device, keep their user data in a folder that the test picks, and the device records bridge calls, screens, rumbles and error reports instead of dispatching them. The [testing guide](../tools/testing.md#the-headless-platform) describes it in detail.

### Services of the platform

- **The bridge.** Platform services such as sign-in or purchases go through `platform::Bridge`, with JSON requests and replies that carry byte buffers next to their JSON, as the [platform bridge guide](../platform/platform-bridge.md) describes.
- **Streams.** Video and audio that native code produces all the time, such as a camera or a microphone, go through the streams of `platform::PluginStreams`, which belong to the process: the process keeps the one registry, which native code reaches through the process and the app through `PlatformPlugin::getStreams`. A `VideoStream` pushes the frames of any thread into its `graphics::ExternalTexture`, which keeps the newest one. An `AudioStream` holds a lock-free ring that one thread writes and the voice that plays it reads, as the [plugin guide](../platform/plugins.md#streams) describes.
- **System.** What the device is, its theme and battery and the clipboard are engine services of `platform::System`, reached with `engine.getSystem()`. It delivers every answer on the frame thread, as [the system from C++](#the-system-from-c) describes.
- **Screens.** The screens of plugins, such as a paywall or a sign-in page, go through `platform::Screens`, reached with `engine.getScreens()`. It opens one screen at a time while the app is active, and covers the app before the platform shows the screen. It routes the end of the screen to the call, or to the next app when the app that opened it is gone, as the [plugin guide](../platform/plugins.md#plugin-screens) describes.

### The system from C++

The function `engine.getSystem()` returns the `haylen::platform::System` of the running app, declared in `haylen/platform/System.hpp`.

| Member | Meaning |
| --- | --- |
| `getInfo()` | The `haylen::platform::SystemInfo`. Its enums `Os` and `DeviceKind` name the operating system and the kind of device. Its empty strings and zeros are the values that the platform does not report. |
| `getTheme()` | The `haylen::platform::Theme`, `Light` or `Dark`. |
| `getBattery()` | The `haylen::platform::Battery`, with its optional `level`, `charging` and `State`. |
| `getPowerSaving()` | A `std::optional<bool>`, empty where the platform does not tell. |
| `getThermalState()` | The `haylen::platform::ThermalState` of `haylen/platform/ThermalState.hpp`, `Unknown` where the platform does not tell. |
| `getTimeZone()` | The IANA name of the time zone, empty where the platform does not tell. |
| `getLanguages()` | The languages that the person prefers, most preferred first, in their canonical form. |
| `getClipboard()` | The text on the clipboard for a paste of the person into a field of the UI. |
| `readClipboard(callback)` | Reads the text on the clipboard for the app and calls back on the frame thread, at a later frame, with a `haylen::platform::SystemAnswer` of `haylen/platform/SystemAnswer.hpp` and the text. The state of the answer is `Granted`, or `Denied` or `Unsupported` with the sentence in `message`. |
| `setClipboard(text, callback)` | Puts the text on the clipboard and calls back at a later frame with a `SystemAnswer`. |

Each callback may be empty when the caller does not want the answer, which then reaches nobody.

The function `graphics::Device::getAdapterName()` names the GPU on its own.

```cpp
const haylen::platform::SystemInfo& info = engine.getSystem().getInfo();
haylen::core::Log::info("Running on {} with {} cores", haylen::platform::SystemInfo::osName(info.os), info.cpuCores);
engine.getSystem().setClipboard(info.deviceModel, [](haylen::platform::SystemAnswer answer) {
    haylen::core::Log::info("The copy {}", answer.state == haylen::platform::SystemAnswer::State::Granted ? "landed" : answer.message);
});
```

## Layers

The engine stands on three layers. The platform layer opens the window, runs the frames, reads the input and holds the entry point of the process. The render hardware interface, `gpu::Device`, draws through one graphics API, with a device for each API. The renderers draw through that interface alone. The engine, the player that plays packages, the service window, the services of each platform and the Lua API are the same on every platform and graphics API. So an app never depends on what opens its window or draws it.

| Layer | Where | What it does |
| --- | --- | --- |
| Engine | `haylen-engine` | The C++ API of the core, which reaches the platform through the services of the plugin contract and the `core::Engine::Setup` of the player, and draws through `gpu::Device`. |
| Lua layer | `haylen-lua` in `engine/lua/` | The Lua bindings, the Lua modules and the Lua player, which reach the core only through its public C++ API. |
| Renderers | `graphics2d::Renderer2D` in `engine/src/2d/graphics/`, owned by `graphics2d::Graphics2DPlugin`, and `graphics3d::Renderer3D` in `engine/src/3d/graphics/`, owned by `graphics3d::Graphics3DPlugin` | Turn the draws of the app into passes and draws of the GPU device through `graphics::Device`, which owns the device and makes textures, render targets and readbacks for the renderers of every dimension. Each renderer is a `graphics::FrameSource` of the `graphics::FrameComposer` of the engine, which orders the entries of every renderer and builds the frame from the passes that they add to its `graphics::RenderGraph`. The renderer of a plugin joins the frame the same way. |
| Player | `platform::Player` in `engine/src/runtime/Player.hpp` | The runtime that every platform layer shares. It reads the command line, opens the package it names or the bundled one, creates the engine, and replaces it whenever the app restarts or launches another. A new engine starts once the player started its GPU device on the window, through `Player::openGpuDevice`, which a browser hands over for WebGPU only in a later turn of its event loop, so the frames run on without an app until then. It hands the app the events of the window and the platform, routes the back button of the platform and ends the splash screen through the window service with the first frame that `Engine::isFrameComplete` reports complete. The runtime of each platform creates it with its `Player::Options`, what the runtime allows: whether the audio library of the engine plays through the device of the system, whether the window stays on the error screen after a failure, as a page does, whether every package plays under an overlay that the embedder edits, whether the debugger may halt the frame thread and who hears what each batch of a development server did, such as a page. |
| Service window | `platform::ServiceWindow` in `engine/src/runtime/ServiceWindow.hpp` | The `platform::Window` of every engine. It forwards to the services that the runtime of the platform installed by capability. |
| Native window | `platform::NativeWindow` in `engine/src/runtime/NativeWindow.hpp` | The window of the platform layer as the system sees it. The services of a platform read it to place text fields, views, menus and accessibility over the app. It is an `NSWindow` on macOS, a `UIWindow` on iOS, iPadOS, Mac Catalyst, tvOS and visionOS, an `HWND` on Windows, an X11 `Window` and its `Display` on Linux, and the `ANativeWindow` of the activity on Android, with the size and scale of the framebuffer. |
| Platform layer | `engine/src/runtime/sdl/`, `engine/src/runtime/worker/`, `engine/src/runtime/android/` | The window, the frames, the events and the entry point: the [SDL platform layer](#the-sdl-platform-layer) on every platform but Android, the [worker layer](#the-worker-layer) in the Worker mode of the web, the [Android runtime](#the-android-runtime), and the runtime of a [port](../platform/ports.md) in the folder that `HAYLEN_PORT_DIR` names, which starts the process with `port::Process::start` and drives the player only through the service `haylen.core.Embedding`. |
| GPU devices | `engine/src/gpu/<api>/` in `haylen-gpu` | The device of each graphics API, which `gpu::Devices` makes, as [the render hardware interface](#the-render-hardware-interface) describes. |

A platform layer provides the window of the engine and holds a runtime that drives the player:

1. **A window service** that provides `haylen.platform.Window`, with what its window does: the size and scale of the framebuffer, fullscreen, the title, the cursor, the mode of the mouse, whether the window can be transparent, closing the window and its focus. Its `endSplashScreen` takes the splash screen of the platform away and shows a desktop window that opened hidden. Its surface part opens the window for a graphics API with `openFor`, tells the API it is open for with `getApi`, whether it has an area with `hasArea` and the surface that the device of that API draws into with `getSurface`, which is `detached` while the platform has no window, such as an activity between two windows. Its `isContextLost` keeps the device that replaces a lost one waiting while the context of the window is lost, its `renewContext` makes a new context for that device, and its `closeSurface` closes the window of an API that failed.
2. **A window** derived from `platform::NativeWindow`. The platform layer installs it in the process with `Process::setWindow` when its window opens and removes it when the window closes.
3. **A runtime** that owns the entry point and drives the player:
    - It calls `Player::create` with the command line and its `Player::Options`. It hears the apps start, fail to start and stop and each frame end through the reports of `haylen.core.Embedding`, which the frame pacer of Apple platforms and the page of the web listen to.
    - It calls `Player::openGpuDevice` until it returns `true`, which opens the window through the window service for the graphics APIs of the app in order and starts the device of the first one that starts through `gpu::Devices`, then installs its window and calls `Player::initialize`. A runtime without a window to open before the first app calls `Player::initialize` alone, which starts the device the same way.
    - It offers every refresh of its display to `haylen.platform.FrameDriver` and calls `Player::frame` with the seconds that the driver answers when the refresh plays a frame, as [the frame driver](#the-frame-driver) describes. The player replaces a GPU device that stopped working at the start of the frame, on which the app goes on, and plays nothing while the device cannot take the frame, as the [RHI guide](../graphics/rhi.md#lost-devices) describes.
    - It turns the events of its window into `platform::Event` values for `Player::handleEvent`. The player resizes the device to the surface of the window before the app hears the event `resized`.
    - It asks `Player::routeBack` where a press of the back button of the platform goes: to the system only from an app that nothing launched and that does not take back, and to the app as escape everywhere else.
    - It calls `Player::cleanup` when the window closes.

### The render hardware interface

A GPU device implements `gpu::Device` (`engine/include/haylen/gpu/Device.hpp`), the render hardware interface of Haylen. The devices live in the namespace `haylen::gpu::<api>`, one folder each under `engine/src/gpu/`: `metal`, `d3d12`, `d3d11` with the shared `direct3d`, `vulkan`, `opengl` for OpenGL, OpenGL ES and WebGL2, and `webgpu`. They form the static library `haylen-gpu` with `gpu::Devices`, which makes the device of an API, prepares the ones that start asynchronously and orders the APIs of each platform. The platform layer hands a device its window as a `gpu::Surface`. The [RHI guide](../graphics/rhi.md) describes the contract, the frame, the capabilities of each API, how an app chooses its API and the status of every device.

The device of the headless platform, `gpu::NullDevice` in `engine/src/gpu/`, implements the same contract without a GPU and checks every call against it. So the tests of the engine catch a renderer that breaks the contract that every device relies on, as the [testing guide](../tools/testing.md#the-headless-platform) describes, and the [GPU tests](../tools/testing.md#the-gpu-tests) run the same conformance suite on every real device. The test `LayerIsolationTest` of `tools/tests/repository/test_layer_isolation.py` keeps the layers apart: no Lua binding includes a host or a platform folder, no file outside the SDL platform layer and its tests includes SDL or calls it, and no file outside the GPU devices and their tests includes the headers of a graphics API.

### The Android runtime

Android apps run in `dev.haylen.HaylenActivity`, a GameActivity of AndroidX, which the Android runtime runs instead of SDL. The runtime of `engine/src/runtime/android/` takes the native side of GameActivity through its callbacks. It does not use the native app glue of the games libraries, because the glue lets a key filter decide every key event on its own, while the press of a key must decide for its release. The classes live in the namespace `haylen::platform::android`.

| Class | File | What it does |
| --- | --- | --- |
| `android::Runtime` | `Runtime.hpp` | The entry point `GameActivity_onCreate`, the holds of plugins and the one frame thread of the process. The first activity or the first hold of the engine starts the thread, which creates the player and starts the app with the first frame that the activity shows, or at once without an activity. Each activity joins the engine that runs and leaves it when it is destroyed, and the thread ends the app when it quits, or once no activity is joined, none relaunches and no hold lasts. An activity that the system relaunches, such as for a new palette of the system, leaves the app running for the activity that comes next, so the app keeps its state. A quit finishes the activity and the process lives on, since an `exit()` would run the destructors of static objects while the threads of Android still use them. |
| `android::MessageQueue` | `MessageQueue.hpp` | Carries the callbacks of the UI thread, and the holds and displays of plugins from any thread, to the frame thread in order: the activities that join and leave, the lifecycle, the window, the input and the tasks of the displays of plugins. It grows when a slow frame fills it, so no release of a key or a touch is lost. The callbacks that end the window or the activity wait until the frame thread let go of them. |
| `android::HandledMessages` | `HandledMessages.hpp` | Tells the threads that wait for a message which messages the frame thread handled. The frame thread marks as handled every message it took, so a later pass that takes nothing, such as the last pass of a frame thread that ends the app, never lowers the mark, and an activity that the system destroys while the app starts or ends, such as one that relaunches for a new palette of the system, always returns from its callback. `HandledMessagesTests.cpp` tests it. |
| `android::FramePacer` | `FramePacer.hpp` | Decides when the app plays. A resumed activity with a window draws a frame for each refresh of the display, which the Choreographer paces from Android 10 on and the swap of each frame before it, where a frame that presents nothing waits for the next refresh of the display instead. A paused activity, or an engine without an activity, ticks the app every 100 milliseconds, so timers and callbacks go on under another activity and in the background, and a display of a plugin that shows the app draws a frame for each refresh, also without an activity. `FramePacerTests.cpp` tests it. |
| `android::KeyClaims` | `KeyClaims.hpp` | Remembers which keys the app took from the views. The press of a key decides for its repeats and its release, so a release whose press went to a text field never reaches the app. `KeyClaimsTests.cpp` tests it. |
| `android::InputEvents` | `InputEvents.hpp` | Turns the input of GameActivity into engine events: controllers, the wheels of mice, keys with the characters they type, and touches in framebuffer pixels. |
| `android::Graphics` | `Graphics.hpp` | Opens the window of the activity for each graphics API that the player tries, which is Vulkan and then OpenGL ES unless `window.graphicsApis` of `haylen.json` says otherwise: the `ANativeWindow` itself for Vulkan, and the EGL context of the activity for OpenGL ES, which a new one replaces once the GPU lost it. It hands the device the window as it comes and goes, through `attachSurface` and `detachSurface`, and the OpenGL ES device a drawable of its EGL context for the surface of each display of a plugin. |
| `android::EglContext` | `EglContext.hpp` | The `gpu::GlContext` of OpenGL ES. It asks for the newest version that the device declares and lasts while the activity lives. Its window surface comes and goes with the window, and without one the context stays current on no surface, so the ticks of a paused app still create and release GPU objects. It asks for a robust context where EGL offers one, so a reset of the GPU loses the context instead of leaving it broken, and counts that loss for the device that draws through it. |
| `android::WindowService` | `WindowService.hpp` | The window of `haylen.platform.Window`, whose surface part `android::Graphics` opens. The window always fills the screen, so it is always fullscreen and has no title and no style. |
| `android::Pointer` | `Pointer.hpp` | The cursor and the mouse modes of the window, which `HaylenPointer` shows through `PointerIcon` and locks through the pointer capture of the surface. |
| `android::Context` | `Context.hpp` | The asset manager and the files folder of the application, which `HaylenEngine` hands over when it loads the library, so the app reads its package and keeps its files with or without an activity. |
| `android::PluginDisplays` | `PluginDisplays.hpp` | The displays that plugins add over their `Surface` through `HaylenDisplay`, which it hands to the `ProvidedDisplays` of the process on the frame thread. Removing one returns once the GPU device let go of its surface. |
| `android::Window` | `Window.hpp` | The `ANativeWindow` of the activity that is joined. An app that caps its pixel density on a denser screen draws into buffers of fewer pixels than the window, which the system stretches over it. |

The Java side of `HaylenActivity` reports the insets, the density, the orientation, the theme and the warnings of low memory itself, and keeps the state that outlives the process, so the runtime leaves those callbacks of GameActivity unused. Back reaches the app through the back callback of the activity, as the [window reference](../lua-api/window.md) describes.

### The SDL platform layer

The SDL platform layer in `engine/src/runtime/sdl/` opens the window, runs the frames and reads the input on macOS, Windows, Linux, iOS, iPadOS, Mac Catalyst, tvOS, visionOS and the web, through SDL 3. Its classes live in the namespace `haylen::platform::sdl`, which names the folder inside the platform context, as the devices of each graphics API live in `haylen::gpu::<api>`, so its classes keep short names such as `Window` without meeting `platform::Window`. The GPU devices of `haylen-gpu` draw its frames, so it adds no device of its own. The layer holds only SDL: a condition on the system in one of its sources only chooses what SDL itself offers on that system, such as its hints, its subsystems or the properties of its windows. What a platform does around SDL reaches the layer as a service or as a part that the entry of the platform hands the runtime, and the code of one platform lives in `apple/` and `linux/`.

| Class | File | What it does |
| --- | --- | --- |
| `Runtime` | `Runtime.hpp` | Enters the main callbacks of SDL with `SDL_EnterAppMainCallbacks`, so the same frames run on the loop of Windows and Linux, the display links of AppKit and UIKit and the animation frames of the browser. It opens the window and its first device through `platform::Player::openGpuDevice`, which waits for an API that `gpu::Devices::prepare` still prepares, such as WebGPU, before the app starts, and drives the player, which resizes the device to the drawable and replaces a device that stopped working. The entry files of the platform folders add an `sdl::Layer` with the `Runtime::Parts` of their platform to the capabilities of their runtime, start the process and call it: `platform::apple::Main`, whose services add the layer with the parts of the `sdl::apple::Application` instance, `platform::windows::Main`, `platform::linux::Main` and `platform::web::Main`. The layer also keeps the command line and the runtime whose window lives, which the callbacks of SDL and of the system without a data pointer reach through the process. The parts hold what differs on each platform, such as what the player allows, the frame pacer, the application of AppKit or UIKit, the input that the platform reads on its own, the screen readers of Linux, the windows of outputs that the screen readers of the desktops read, the displays of a Wayland session and the canvas of a page with the size of its drawable, and a part left empty keeps the behavior of SDL. |
| `WindowService` | `WindowService.hpp` | The window of `haylen.platform.Window`, whose window SDL opens for each graphics API that the player tries: the framebuffer, the scale, fullscreen, the title, the cursors, the mode of the mouse, closing and the focus of the window, and the surface of each API. |
| `Window` | `Window.hpp` | The window of SDL for one graphics API: a Metal layer, a Vulkan window or a context of OpenGL, OpenGL ES or WebGL2, which fills the `gpu::Surface` of the device and the native handles of the services. |
| `TextInput` | `TextInput.hpp` | The text input of Windows and Linux, which type through the text events of SDL. It hands SDL the line of the caret of the focused field with `SDL_SetTextInputArea`, so the input methods open their windows at the field. Apple platforms, Android and the web edit text in the native fields of their services instead. |
| `GlContext` | `GlContext.hpp` | The `gpu::GlContext` of a window of OpenGL, OpenGL ES or WebGL2. |
| `Events`, `Keys` | `Events.hpp`, `Keys.hpp` | Turn the events of SDL into engine events in framebuffer pixels, with keys by their place on the keyboard and every finger on the screen with each change. `engine/tests/runtime/sdl/EventsTests.cpp` tests them. |
| `FrameTimer` | `FrameTimer.hpp` | Smooths the seconds between the frames that the display paces. |
| `FullscreenRequest` | `FullscreenRequest.hpp` | Holds the change of fullscreen that the app asked for until SDL reports that the window entered or left fullscreen, since systems such as macOS animate the window into its mode after SDL returns. A window that goes fullscreen on another display first leaves the fullscreen it holds, and the request keeps that display until SDL reports that the window left, so the frame thread never waits for the animation. A newer change replaces it and a window that closes ends it, so each answer arrives once. `engine/tests/runtime/sdl/FullscreenRequestTests.cpp` tests it. |
| `Gamepads` | `Gamepads.hpp` | Reads the controllers through the gamepad API of SDL on macOS, Windows, Linux and the web, each in the slot it took when it connected, and rumbles them. UIKit apps read theirs through `platform::apple::Gamepads` instead, since SDL reads them through GameController there too, and outside tvOS `apple::Gamepads::claim` gives the view of the app the `GCEventInteraction` of gamepads from iOS 18 and visionOS 2, so UIKit turns no button of a controller into a key. `engine/tests/runtime/sdl/GamepadsTests.cpp` tests it with the virtual controllers of SDL. |
| `sdl::apple::Application`, `HaylenAppDelegate`, `HaylenSceneDelegate`, `HaylenRootViewController` | `apple/` | The application of macOS with its delegate, which SDL leaves to the runtime and which the process keeps among the capabilities of its runtime with the frame pacer of the app, the application and scene delegate of UIKit, which derives from the one of SDL, and the view controller of the window, which answers UIKit with the status bar of the app. They hand the events of the app and its scenes to native plugins, and the scene delegate answers UIKit with the configuration of each scene by its role, the scenes of the roles that plugins declare with the classes of `platform::apple::Scenes`, which `platform::PluginScenes` keeps by role. |
| `FramePacer` | `FramePacer.hpp` | The frames of a window that the window system offers, which the runtime plays instead of the rate of the main callbacks of SDL: each frame wakes the main callbacks with an event of the pacer, and the iteration after it plays the frame. `sdl::apple::FramePacer` and `sdl::linux::WaylandFramePacer` implement it. |
| `sdl::apple::FramePacer`, `HaylenFramePacer` | `apple/` | The frames of an app of every Apple platform. The main callbacks of SDL wait for events in the run loop of AppKit or UIKit, in the mode `waitevent` of `SDL_HINT_MAIN_CALLBACK_RATE`, which [`sdl-uikit-wait-event.patch`](../tools/build.md#sdl-uikit-wait-eventpatch) brings to UIKit, and a display link wakes them with an event at each frame, so the main thread waits in the run loop between the frames as the one of every native app does, and tools that wait for the app to go idle, such as XCUITest, find it idle. Where the GPU device paces the window through `gpu::Device::paceWindow`, which the Metal device does with the `CAMetalDisplayLink` of the layer of the window from macOS 14, iOS 17 and tvOS 17 on, a frame comes when the display link offers the next drawable of the window. Elsewhere the display link of the screen of the window on macOS, or a `CADisplayLink` on UIKit, plays the frames. While a macOS window shows nothing, which no display paces, a timer of the run loop plays the frames instead, and UIKit stops the display links of an app in the background by itself. |
| `sdl::apple::ControllerInput` | `apple/` | The way game controllers and the Siri Remote reach a tvOS app. The root view controller of SDL is a `GCEventViewController`, whose `controllerUserInteractionEnabled` the runtime turns on after a frame only while back goes to the system, so B and Menu then return to the Home screen through UIKit, and off everywhere else, a launched app included, so the presses reach the app only through GameController and B of a gamepad stays a button of the game. While it is off, the Menu, select and play and pause buttons of the remote post the escape, enter and pause keys that UIKit gives them. |
| `sdl::linux::WaylandFramePacer` | `linux/` | The frames of a window of a Wayland session, which follow the frame callbacks of its surface, as [Wayland](#wayland) describes. The main callbacks of SDL wait for events, and each callback wakes them with an event, as does a timer at the hidden rate. `platform::FrameCallbackGate` decides which frames present, and `engine/tests/runtime/FrameCallbackGateTests.cpp` tests it. |
| `sdl::linux::Displays`, `sdl::linux::WaylandDisplays` | `linux/` | The displays of Linux, which the displays service reads from X11 in an X11 session and through SDL from the outputs that the compositor announces in a Wayland session, where each display takes the name of its output as its id. The entry of Linux hands the runtime the lookup of the display of SDL that shows a display of the engine, and has the window of a Wayland session show at once, since the compositor takes the frames of a window only once it shows. |
| `sdl::linux::Desktop`, `sdl::linux::WaylandDesktop` | `linux/` | The desktop window of Linux, which goes to `platform::linux::X11Desktop` in an X11 session and to `sdl::linux::WaylandDesktop` in a Wayland session. The desktop of Wayland gives the window its decorations and its size through SDL lets clicks through outside the regions of the app through the input region of its surface, whose rectangles `platform::linux::WaylandInputRegion` fills, and hands the compositor the move of the window with the seat and the serial of the press of the left button, which [`sdl-wayland-press-serial.patch`](../tools/build.md#sdl-wayland-press-serialpatch) publishes. It answers `unsupported` with the reason for a place, a level above the other windows and leaving the taskbar, which the compositor keeps to itself. |

Some input comes from the platform itself, because SDL leaves it out. The scrolls of macOS come from AppKit through `platform::apple::Scroll`, with the phases of the trackpad, and the scrolls of the web come from the page, with the units of the browser. Both reach the app in the order of the events of SDL. UIKit apps take the scrolls of a pointer that the scene does not lock from UIKit through `HaylenScrollGesture`, in points of the view with the phases of the gesture, since SDL reads the wheel through GameController, which sees only the mice of the hardware. SDL takes the keys of keyboards from the presses of UIKit there, and the buttons of a pointer from UIKit while the scene does not lock it, so they arrive from every source, such as Voice Control, Switch Control, remote control and UI tests. Linux apps open their window on X11 first, also through XWayland in a Wayland session, since Wayland lets no app place its window, keep it above the others, leave the taskbar or let clicks through, and a session without X11 opens it on Wayland.

### The worker layer

The worker layer in `engine/src/runtime/worker/` runs the web runtime in the Worker mode, in a dedicated worker whose page owns the document, as [hosting the runtime](../tools/build.md#hosting-the-runtime) describes. SDL reads the document on the page, which a worker lacks, so the worker layer takes what the page reads and posts. Its classes live in the namespace `haylen::platform::worker`, and the services of the web folder serve both layers, since they reach the page through `Module.haylen`, which the engine side answers in the worker from the state that the page posts or by posting the call to the page.

| Class | File | Role |
| --- | --- | --- |
| `Runtime` | `Runtime.hpp` | Runs the frames on the animation frames of the worker, or on timers while the page hides, tries the graphics APIs in the order of the app, drives the player, follows the size of the canvas box, reads the controllers that the page posts at every frame and takes the input of the page through the exports `haylen_worker_key`, `haylen_worker_mouse`, `haylen_worker_touch`, `haylen_worker_scroll`, `haylen_worker_change` and `haylen_worker_visibility`. A browser without the animation frames of workers gets the reason instead of frames. |
| `Window` | `Window.hpp` | The `OffscreenCanvas` of the worker, which the selector `#canvas` names for Emscripten, with the size of the canvas box that the page reports, the pixel density cap, and the WebGL2 context of `GlContext` for WebGL2. |
| `Events` | `Events.hpp` | Turns the keys by their `code`, the pointers and the scrolls that the page posts into the events of the engine, with `Keys` for the codes and `platform::Touches`, which the SDL platform layer shares, for the fingers. |
| `Gamepads` | `Gamepads.hpp` | The controllers in the standard mapping of the Gamepad API, each in the slot it took when it connected, with the labels of the vendor that the browser writes into its `id`, which the services of the web folder read and rumble through the page in the Worker mode. |

`Keys`, `Events` and `Gamepads` hold no code of Emscripten, so the tests of every desktop run them.

## The frame

`Engine::frame(frameSeconds)` runs one frame as a list of stages in order, which the [plugins guide](plugins.md#stages-of-the-frame) describes for the plugins that hook them. The frame runner of the kernel, `engine/src/core/kernel/FrameRunner.cpp`, holds the parts of each stage. In each stage the engine runs its own steps and then the hooks of the plugins, in the order that their `before` and `after` give and otherwise in the order of the plugin set. Before the first stage, the app takes the covers of the native views of plugins and of native libraries and the screen of a plugin that shows, so native UI that started or stopped covering the app makes it inactive, halted and muted, or brings it back. The viewport updates from the framebuffer size, the design size, the scaling policy and the safe area, widened by the edges that native views reserve, and the frame clock advances with the frame time, cut to `maxFrameTime` and scaled by the time scale, or by zero while the app is halted, and drops the scaled time beyond the `maxFixedSteps` fixed steps that a frame runs.

1. **`haylen.stage.platform`.**
    - An app that leaves the error screen publishes `appRecovered` here. An app whose start waited for its holds starts in the first frame after they end, as [the start holds](#resource-ownership) describe.
    - The engine publishes changes of fullscreen, orientation, safe area, the fold and the cutouts on its `EventBus`, and the events that the plugins of the process queued.
    - `Bridge::pump()` delivers bridge replies and native events, with the batched events of a name as one list. `System::pump()` delivers the answers of opened urls and publishes the changes of the theme and the battery. The links, the media session and the accessibility of the app deliver their commands and changes, and tweens learn whether the system asks for reduced motion. `Screens::pump()` delivers the ends of screens, their cancellations and their timeouts, and sends the end of a screen that an earlier app opened as the retained event `<plugin>.screenRestored`. The engine applies the cover of the app again after it, so a task that awaits a screen sees the app uncovered once the screen ended.
    - The hooks of the plugins run. There the audio plugin advances its mixer with the real frame time, also while the app is halted, and keeps the output in step with the app state, and the plugins that move something by themselves ask for the frame through `Frames::requestFrame`.
2. **`haylen.stage.input`.** The input plugin runs first. The input of the player that arrived since the last frame reaches the listeners of `input::Input::listen`, one input after another in the order it arrived, and the text field that the app draws takes its edits. A scene listens with its lifetime as the owner and hears only what arrives while `SceneManager::isTakingInput` holds for it. The plugin reads the gamepads of the platform, the action map updates from every device, touches and gestures update, and the gamepads that connected or disconnected are announced, those of the start in the first frame. The action map is blocked while the app is halted or a scene change holds input back, so held actions read as up until they are released. Then the hooks of the other plugins run.
3. **`haylen.stage.preUpdate`.**
    - The error screen updates while it shows. Unless the app is in the background, the asset manager finalizes the assets that finished decoding and creates their GPU objects. It goes on until the upload budget of the frame runs out, and it finalizes at least one per frame. A type that creates its GPU objects in steps through the `upload` of `assets::Manager::Type`, such as the textures, materials and meshes of a model, makes at least one step per frame and goes on from the next step in the next frame.
    - `JobSystem::poll(budget)` advances Varn's event loop within a budget of a quarter of the frame time, between 1 and 8 milliseconds. Promises settle, `async` tasks and scene tasks resume, Varn timers fire, HTTP and socket callbacks run, and completions posted from worker threads run, such as decoded assets that join the upload queue. The loop works in passes. Each pass takes the jobs that were queued and the timers that were due when it started, and then serves every socket until it would block. Passes repeat while they make progress and the budget lasts. So a task that awaits a promise settled during a pass, or a timer of zero milliseconds, resumes in the next pass of the same frame, or in the next frame once the budget is spent. A poll overruns its budget by at most one job and one pass over the sockets, so tasks that wake in great numbers spread over frames instead of holding one up. `Engine::getEventLoopPoll` keeps what the poll reported, which the debug overlay and `debug.stats()` show. A reply of the platform settles its promise before the poll, so a task that awaits a reply resumes in the frame that the reply reaches.
    - An app that redraws on change decides whether the frame updates and draws, as [redraw on change](#redraw-on-change) describes. A frame that it skips runs neither the fixed steps, the updates, the drawing nor the submit, lets only the time of the timers pass and keeps its time out of the fixed steps, and an app that redraws always runs every step.
    - Unless the app is in the background, the hooks of the plugins run. There the graphics plugin uploads the newest frame of every external texture that the app holds, such as a video or a video stream of a plugin, into its texture, after the video plugin pushed the frames of the videos.
4. **`haylen.stage.fixedUpdate`.** For each step the clock owes, the hooks of the plugins run with the step, where the nodes plugin first moves the origin of the 3D trees that [follow a node](../3d/world-cells.md#worlds-of-many-kilometers), the scenes plugin runs `fixedUpdate` of the top scene and the tweens plugin then advances the fixed-step tweens.
5. **`haylen.stage.update`.** The hooks of the plugins run, where the timers plugin first fires the timers that are due and the tweens plugin then advances the tweens. The scenes plugin runs after the other built-in plugins and the scripts, and a plugin of the app that updates before the scenes names `haylen.scenes` in the `before` of its hook. In the hook of the scenes plugin, loads that finished or failed settle, the pending scene change moves through its phases, the loading view updates and the top scene runs `update`.
6. **`haylen.stage.lateUpdate`.** The hooks of the plugins work on what the scenes changed before anything draws. The nodes plugin first runs the components that move nodes, such as bodies, then the scenes plugin runs `lateUpdate` of the top scene and the autoloads follow, and the nodes plugin then runs the components that follow their nodes, such as lights and sounds.
7. **`haylen.stage.prepareRender`.** The renderer begins the frame, and the hooks of the plugins run before any view draws, where the scenes plugin works out the views of the frame with `SceneManager::prepareViews`, the `core::SceneView` values that plugins read through `getViews`. Without the scenes plugin the frame has one view, the current one.
8. **`haylen.stage.render` and `haylen.stage.ui`, once for each view.** The hooks of `haylen.stage.render` draw the world of the view, where the scenes plugin first draws the effect of a transition and then the scenes and the loading view, and the hooks of `haylen.stage.ui` draw its UI, where the scenes plugin first draws the UI of the scenes and the loading view. A hook whose drawing belongs to the current scenes, such as the screens of the UI and the autoloads of a Lua app, draws only in the view whose `current` is true.
    - During a scene transition, the scenes before and after the change do this inside a capture of their own image. The plugins draw with the current scenes, the UI draws the GUIs of each scene into its image, and the view of the effect draws the effect on the screen.
    - While the transition holds the covered screen for a load, no scene draws, and the loading view and the plugins draw over the effect.
    - The error screen draws instead of the scenes while it shows, and then neither `haylen.stage.prepareRender` nor the stages of the views run.
9. **`haylen.stage.overlay`.** The engine paints the background of the status bar, and the hooks of the plugins draw over everything.
10. **`haylen.stage.endFrame`.** The renderer submits the whole frame to the GPU device, which draws it into the window of the app and the outputs of other displays, and the reads of the frame start. Then the hooks of the plugins run, where a plugin that left something of the frame undrawn, such as the UI with a picture that is still loading, marks the frame incomplete through `Frames::markIncomplete`.

The frame ends with the `FrameQueue`, which runs the calls posted during the frame, such as queued events and deferred signal slots. The graphics device destroys released GPU objects, input closes the frame by clearing its pressed and released edges, and the profiler closes the frame.

A halted app, which the lifecycle options decide by the app state, skips the stages from `haylen.stage.fixedUpdate` to `haylen.stage.lateUpdate` and advances the clock by zero. An app in the background, or under an opaque screen of a plugin, also skips the stages that draw, like a covered app once it drew its covered frame, as the [lifecycle guide](lifecycle.md) explains. The game pause of `Engine::setPaused` gates scenes, autoloads, timers and tweens by their `ProcessMode` inside those stages.

Once `Engine::frame` returned, `Player::frame` asks the presenter of the engine for `beforeInputSample` of the next frame, and the presenter of the engine waits for the display through `gpu::Device::waitForDisplay`, which returns once the displays can take another frame, as [presenters](../graphics/rendering.md#presenters) describe. Every platform layer reads the events of the next frame only after that, so input reaches the screen as soon as the display allows, as [frame pacing](../graphics/rhi.md#frame-pacing) describes.

### A frame with 3D

A frame that steps physics, plays animations and draws a 3D world, 2D canvases and a GUI runs these steps in this order. Each step reads what the steps before it left, so a character, the sword in its hand and the light on the sword all show the same moment.

| Step | Stage | What happens |
| --- | --- | --- |
| Input | `haylen.stage.input` | The action map, the touches and the gestures take the input of the frame. An XR session places its headset and hands before them. |
| Loads | `haylen.stage.preUpdate` | Assets that finished decoding become GPU objects, tasks and promises resume, and the renderers begin their frame. |
| Physics | `haylen.stage.fixedUpdate` | For each fixed step, the nodes that interpolate go back to where the last step left them, the origins of the 3D trees follow their nodes and `fixedUpdate` of the scene runs, where the app steps its physics worlds with `world:step(seconds)`. The tweens of the fixed step follow, and then the components of the phase `fixedUpdate`. |
| Step motion | `haylen.stage.update` | The nodes that interpolate take their places between the last two steps, before anything else of the stage. |
| Animation | `haylen.stage.update` | Timers and tweens advance, and the animators play their clips, layers and modifiers on their poses. |
| Scene | `haylen.stage.update` | The `update` of the scene runs last in the stage, so it reads the poses of this frame. |
| Movers | `haylen.stage.lateUpdate` | The components of the phase `lateUpdate` move their nodes: the attachments to bones, and then the bodies and the vehicles, blended between the last two steps in a world that interpolates. |
| World places | `haylen.stage.lateUpdate` | Every tree of nodes computes the world places of what changed, large changes on the worker threads. |
| Late scene | `haylen.stage.lateUpdate` | The `lateUpdate` of the scene and then of the autoloads runs, where a camera follows what moved. The trees then compute the places of what those moved. |
| Followers | `haylen.stage.lateUpdate` | The components of the phase `afterTransforms` take the places of their nodes: listeners, sounds, lights, decals, reflection probes, environments, sprites, texts, panels of GUIs and particles. |
| Meshes | `haylen.stage.prepareRender` | The meshes of the nodes that moved take their new places in the render worlds, and the GUIs on panels of the world draw into the images of their panels. |
| Drawing | `haylen.stage.render`, `haylen.stage.ui` and `haylen.stage.overlay` | The scene hands its cameras to the 3D renderer and draws its canvases, the GUIs draw over them, and the overlays and the debug drawings come last. Nothing reaches the GPU yet. |
| Submit | `haylen.stage.endFrame` | The frame composer prepares, uploads and draws the frame on the GPU device, in [the order of the passes](../3d/rendering.md#the-order-of-the-passes). |

The [phases of components](../3d/nodes.md#phases-of-components) say which component runs when, and [scenes](../lua-api/scene.md) list the hooks of a scene. The submit runs the steps of the [frame composition](../graphics/rendering.md#frame-composition), the 3D rendering guide tells [the order of the passes](../3d/rendering.md#the-order-of-the-passes) of its views, and the performance guide [what they cost](../3d/performance.md#what-a-frame-costs).

```lua
function Game:fixedUpdate(step)
    self.world:step(step)
end

function Game:lateUpdate()
    self.camera:lookAt(self.car.worldPosition)
end

function Game:render()
    graphics3d.render(self.view, self.camera)
end
```

### Frame rate

The platform layer plays a frame for every refresh of the display by default, at the highest refresh the display has. The frame rate of the app, `window.frameRate` in `haylen.json` or [`window.setFrameRate`](../lua-api/window.md#windowsetframerateframespersecond) in Lua, aims for fewer frames, such as 30 frames per second for a calm screen that saves battery, or caps a window without vsync, which would otherwise draw as fast as it can and spend a whole core. The service window hands the rate to the platform layer through `setFrameRate` of `haylen.platform.Window`, and each one paces its frames where its system does:

- Windows and Linux on X11 sleep between the frames until the next one is due, through the callback rate of SDL, and vsync then shows each frame at the next refresh.
- Linux on Wayland plays a frame at each frame callback of the compositor, as the next section describes.
- Every Apple platform asks the display link that plays the frames from the run loop for the rate, through `preferredFrameRateRange`: the `CAMetalDisplayLink` of the layer of the window from macOS 14, iOS 17 and tvOS 17 on, and before them the display link of the screen of the window on macOS or a `CADisplayLink` on UIKit. Without a rate the display link runs at the highest refresh of the screen, a display with ProMotion slows down to the rate, and on macOS the display link follows the window onto another screen. An iPhone shows more than 60 frames per second only when the `Info.plist` sets `CADisableMinimumFrameDurationOnPhone`, which the Apple backend adds to every app it generates.
- Android asks the system for the refresh that suits the rate through `ANativeWindow_setFrameRate` from Android 11 on, and for the highest refresh of the display without a rate, since a window that asks for nothing may stay at 60 hertz on a faster display. The Choreographer then calls the frames at each refresh.
- The web keeps the animation frames of the browser, one for each refresh, because timers fire too late to pace frames.

Then the frame driver of the process decides which refreshes play a frame, as the next section describes, and the driver of the engine does it through `platform::FrameRateGate`. A refresh plays when it comes no more than a quarter of a frame early, so frames always come a whole number of refreshes apart, and they average the rate when the display refreshes faster than it. A display of 120 hertz shows an app of 60 frames per second at every other refresh, and a display of 144 hertz shows it two or three refreshes apart. The app measures each frame from the one it played before, so the time it sees grows by the real time between its frames.

```lua
local window = require('haylen.window')

window.setFrameRate(30)
print(window.frameRate())
```

### The frame driver

The frame driver, the service `haylen.platform.FrameDriver` of the plugin contract, decides when a frame of the app starts. The runtime of every platform, and of every port, offers each refresh of its display to the driver with `offer`, the time of the refresh and the seconds since the refresh before, and plays a frame only when the driver answers that the refresh plays one, with the seconds that the frame advances the clock of the app. The process provides the driver of the engine, which plays the refreshes that the frame rate of the app keeps and advances each frame by the seconds of every refresh since the frame before, and the service window hands it the frame rate of the app through `setFrameRate`. The runtime asks `getWaitSeconds` how long it may sleep before the next frame is due where it paces the frames with a timer of its own.

A plugin of the process wraps the driver to decide instead, such as an XR runtime that starts each frame when its compositor wants one, or a fixed step that plays every other refresh and advances each frame by the same time:

```cpp
class FixedPacing final : public haylen::core::Plugin, public haylen::platform::FrameDriverProvider {
  public:
    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("my-studio.fixed-pacing");
        definition.setScope(haylen::core::PluginDefinition::Scope::Process);
        definition.wrap(haylen::platform::FrameDriverClient::kName, getObject(), inner);
    }

    void setFrameRate(std::int32_t framesPerSecond) noexcept override {
        haylen::platform::FrameDriverClient(inner).setFrameRate(framesPerSecond);
    }

    // Plays every other refresh and advances each frame by the same step.
    haylen::platform::FrameDriverClient::Start offer(double, double) noexcept override {
        ++refreshes;
        return {.plays = refreshes % 2 == 0, .seconds = kStep};
    }

    double getWaitSeconds(double time) noexcept override {
        return haylen::platform::FrameDriverClient(inner).getWaitSeconds(time);
    }

  private:
    static constexpr double kStep = 1.0 / 30.0;
    HaylenObject inner{};
    std::uint64_t refreshes = 0;
};
```

The frames that the system itself asks for still play without an offer, such as the frames of the ambient mode of a watch and the frames of an Apple app that plays audio in the background, and the dedicated server `haylen-server` keeps the ticks of its own loop.

### Wayland

A Wayland compositor tells a client when it would show a new frame of a window through the frame callback of the frame before, and it holds that callback while it shows nothing of the window, such as when its outputs sleep after some idle minutes or the window sits on a hidden workspace. A swapchain that presents with vsync waits for that callback inside its present, so it would hold the frame thread, with the timers, the network and the audio that the app controls, until the outputs wake. So `platform::sdl::linux::WaylandFramePacer` paces the frames of a window of a Wayland session by those callbacks, the way the display link of macOS paces a window that shows and a timer one that shows nothing:

- The engine asks the compositor for the callback of each frame that may present, before the swapchain commits it. A frame that draws nothing commits the surface without a new frame, so the callback still comes.
- A frame presents only once the callback of the last frame that presented arrived, so the swapchain never waits for the compositor. `platform::FrameCallbackGate` keeps that rule, and the window service tells the engine through `isTakingFrames` of `haylen.platform.Window`.
- While the callbacks come, every frame follows one, so the updates and the presents keep one rate on any refresh, a TV of 50 hertz, a window that the compositor throttles or a display of variable refresh alike.
- Once no callback came for `gpu::Surface::kHeldPresentSeconds`, a quarter of a second, the compositor holds the callbacks, and a timer at the hidden rate, 60 frames per second or the frame rate of the app when it is lower, plays frames that present nothing until the next callback, which presents at once. The only sign that a callback is absent is time, and no refresh of a display or of a compositor that throttles a window comes that far apart, so the bound detects the held callbacks and never waits for them.
- A compositor that suspends the window, with the `suspended` state of xdg-shell, makes SDL report the window as occluded, and the window presents nothing from then on until it shows again.
- A change that a frame updated while the compositor took no frame draws in the first frame that it takes again, also in an app that redraws on change.

The pacer reads the callbacks through the library of Wayland that SDL loaded, on the queue that SDL dispatches, so the engine links no library of Wayland. X11 sessions and the other platforms pace their frames as the previous section says. `FrameCallbackGateTest` checks the rule of the callbacks and the timer, and `TakingFramesTest` checks on the headless platform that the frames run the app without drawing while the window takes no frame and draw again at once when it takes frames.

### Redraw on change

An app updates and draws in every frame by default, which a game needs, since its world moves in every frame. An app of forms, lists and pages shows the same picture for most of its frames, and drawing that picture again costs the GPU and the battery as much as a frame that scrolls. Such an app sets `window.redraw` of `haylen.json` to `"onChange"`, or calls [`window.setRedraw`](../lua-api/window.md#windowsetredrawvalue), and then updates and draws only the frames that something changed in, as user interface toolkits do.

The platform layer keeps playing a frame at every refresh of the display, so input still reaches the app at once. `Engine::frame` always runs the cheap part of the frame: the covers, the viewport, the input, the clock, the news of the platform and the event loop. Then `Engine::takeRedraw` decides whether the frame updates and draws. A frame needs it when any of these holds:

- An event of the platform reached the engine, such as input, a change of the window, of the lifecycle or of the keyboard.
- The event loop ran work, the bridge, the system or a screen of a plugin delivered something, or an event of the `EventBus` reached a listener.
- A timer fires, a tween plays, a scene changes or input is held, such as a finger that rests on the screen or a stick held to one side.
- An asset arrived, the viewport changed, the app has not drawn a complete frame yet, the error screen shows, or a capture of the screen or of the GPU, or a read of the GPU, waits.
- The app asked for it with `window.requestRedraw`, `Engine::requestRedraw` in C++, or a plugin asked for it with `Frames::requestFrame`, or the moment that a request of `Frames::requestFrameAfter` or of `window.requestRedraw({after})` waits for came.

A frame that a change needed is followed by `Engine::kSettleFrames` frames that draw too, because state that follows input a frame behind, such as the hover and the focus of the UI, settles only then. A frame that the decision skips draws nothing, so the picture of the frame before stays on the screen, and `Engine::isDrawing` answers `false`. It still runs the hooks of `haylen.stage.platform` and `haylen.stage.preUpdate`, the audio and the end of the frame, and keeps its time out of the fixed steps with `FrameClock::skipFixedSteps`. The timers plugin counts the time of every frame in `haylen.stage.platform` and asks for the frame that fires a timer, so a timer fires on time, and the frame after a long idle neither makes a tween jump nor runs the fixed steps of the idle time.

A plugin whose drawing moves by itself asks for the next frame with `engine.getFrames().requestFrame(owner)` in every frame while it moves, with its own lifetime, `Plugin::getLifetime`, as the owner, so the request lapses once the plugin stops. A request made in `haylen.stage.platform` counts for the frame it runs in, and a request of a later stage for the next frame. A plugin whose drawing rests until a known moment, such as a caret that blinks, asks instead with `engine.getFrames().requestFrameAfter(owner, seconds)` for the frame that comes once the seconds passed, so the frames between draw nothing. An owner holds one such request, at the earliest moment that it asked for, and the request lapses once its frame comes or its owner ends. Its seconds count the time of `Frames::getTime`, the time of the frames that could draw, which passes while the app skips frames and stops while the app is halted, in the background, covered or without area. The engine asks no plugin whether it moves, so a frame that nothing requested costs nothing. The built-in plugins that change what they draw by themselves ask for frames in `haylen.stage.platform`:

| Plugin | Asks for frames while |
| --- | --- |
| `animation2d` | A sprite animator, a clip player or an animated batch that Lua made plays. |
| `animation3d` | A clip player or a pose batch that Lua made moves. |
| `audio` | The output changed its state, which the next update publishes. |
| `content` | The update screen shows the progress of the content that the start waits for. |
| `debug` | The statistics, the inspector or a trace show. |
| `graphics` | An external texture holds a frame that it did not upload yet. |
| `jobs` | Lua jobs wait for the next frame. |
| `net` | A WebSocket or a TCP socket has bytes that wait to be written to the network, so code that sends no faster than the connection carries sees its buffered amount fall. |
| `nodes` | A component of a tree that it runs moves by itself, such as the particles of a 2D node that live or an animator of 2D or 3D nodes that plays, as its pool answers through `nodes::ComponentPool::isAnimating`. |
| `particles2d` | An emitter, a system or a trail that Lua made lives. |
| `particles3d` | An emitter, a system or a trail that draws lives. |
| `physics2d` | A physics world has awake bodies. |
| `physics3d` | A world that the plugin made has awake bodies. |
| `returnHold` | A hold that leaves a launched app lasts. |
| `text` | Rich text that the last frame drew has an effect or a reveal that runs. |
| `timers` | A timer is due, so it fires in the update of the frame. |
| `tweens` | A tween plays that the clock advances, by its process mode and the game pause. |
| `ui` | Something of the UI still moves, a part of it waits for a known moment, which it asks for alone, a transition or a presentation of the navigation moves, the UI backend settles, or events of the GUIs wait for the next update. |
| `video` | A video loads or plays. |

The UI learns what moves while it draws: every part of it that moves calls `ui::Context::requestFrame`. Examples are an area that glides or springs back, a collection whose cells slide or fade, a toggle whose knob slides, a carousel that turns, a spinner, rich text with effects and a message that comes in, leaves or moves. A part that rests until a known moment calls `ui::Context::requestFrameAfter` instead, and the UI plugin asks `Frames::requestFrameAfter` for the earliest of those moments, so an app that rests with a field open draws only the frames where its caret shows or hides. Those parts are a caret that blinks, a tooltip that waits for its delay, a carousel that waits to turn and a message that waits for the end of its time. The time of the UI is the time of `Frames::getTime`, so a wait that skipped frames ends on time. The plugins of hot reload, of the network, of localization and of the console call `Engine::requestRedraw` once they applied a reload, delivered an event of a socket, changed the language or ran a line, and the UI calls it once a GUI mounts or unmounts or a message shows.

Code of the app that moves something by itself in its `update` hooks, such as a game, keeps the default, or calls `window.requestRedraw` in every frame it moves something. Code whose picture changes at a known moment, such as a clock that shows the seconds, calls `window.requestRedraw({after = seconds})` for the frame of that moment.

A frame that draws nothing presents nothing, so the swapchain of every GPU device keeps showing its last image: the layer of Metal, the swapchains of Vulkan and DXGI, the buffers of OpenGL, OpenGL ES and EGL, and the canvases of WebGPU and WebGL2. The platform layer paces a frame without a present at the refresh of the display, since no present paces it. The SDL platform layer of Windows and Linux sets the callback rate of SDL to the refresh of the display of the window. The display links of AppKit and UIKit, the Choreographer of Android and the animation frames of the browser pace every frame anyway. An Android device without the frame callback of the Choreographer waits for the next refresh through a `platform::FrameRateGate`. A window of a desktop that the system shows again without its picture, which SDL reports as exposed, asks the app for a frame through `Player::requestRedraw`.

```lua
local window = require('haylen.window')

-- The settings screen of a game draws only what changes, and its levels draw every frame again.
window.setRedraw('onChange')
print(window.redraw())
window.setRedraw('always')
```

### Events between frames

Platform events arrive between frames through `Engine::handleEvent`, which hands them to the input plugin first. The mouse and the fingers reach the app as the device that the app asked for, which may turn one event into several, and the scroll speed of the app scales every scroll. Input then converts positions to design coordinates. An engine without the input plugin takes no input of the player. The other events of the platform update the state of the engine and publish one event of the bus each, such as `Engine::AppBackground`, whose listeners run in the order of their priorities: the plugins that act before the app, at `EventBus::kBeforeApp`, such as the audio that resumes and the UI that follows the focus, then the app, then the plugins that act after it, at `EventBus::kAfterApp`, such as the storage that saves what the listeners of the app changed. An event of a C++ type reaches every listener even when one of them fails, so a plugin that keeps data still saves it when the app goes to the background. The input of the player, keys, text, the mouse and touches, updates the state of the input at once, so `isKeyDown` reads it before the next frame, and waits for the stage `haylen.stage.input` of the next frame to reach the listeners of the input in the order it arrived. The input that the app or a plugin posts through `Engine::postInput` takes the same path at the start of the next frame, marked as posted, so the UI lets it type into a field while the native field of the platform edits it.

### Errors

An exception that app code throws during an update, a draw, the submission or an event goes to `Engine::reportError`. The engine then does these things:

1. It keeps the first error as a `core::AppError` and logs its report as plain text. An error that comes while the error screen shows reaches the log alone, once when every frame raises the same one.
2. It hands the JSON report to the native parts of plugins and to the error handlers of native libraries.
3. It queues the event `appErrorRaised`.
4. From then on it skips the fixed steps, the updates, scene events and the draw hooks of scenes and plugins, and draws the error screen instead.

Varn's event loop, the bridge and the hooks of `haylen.stage.preUpdate` and `haylen.stage.endFrame` keep running, so the hot reload plugin and the web page can restart the app.

The engine records where every error came from through `Engine::PhaseScope`. The start of the app, scene hooks that load, enter, exit, unload, pause or resume, autoloads that start or stop, and tasks that failed run in the phase `Lifecycle`. An error that leaves such a scope counts as a lifecycle error wherever the engine reports it. Frame code and reloads run in the phases `Frame` and `Reload`.

The engine leaves the error screen in three ways:

- `Engine::clearError` leaves the error screen of an error that is not of the lifecycle at once. Hot reload calls it once a reload fixed the code.
- `Engine::recover` leaves the error screen at the start of the next frame. The error screen of an app that `Engine::setRecoverable` made recoverable calls it. The engine publishes `appRecovered` with the error before the updates, and the app runs on.
- `Engine::requestRestart` asks for a restart from a hook. The runtime replaces the engine after the frame, when no engine code is on the stack.

### The log

C++ code writes to the same log through `haylen::core::Log`. Its methods `debug`, `info`, `warning` and `error` format the message with `std::format`, and `Log::setLevel` is the same level as `log.setLevel`. The method `Log::addListener` receives every line that the log writes, from any thread.

```cpp
#include <cstddef>

#include "haylen/core/Log.hpp"

class MapLoader final {
  public:
    void finish(std::size_t tiles) {
        haylen::core::Log::info("The map has {} tiles.", tiles);
    }
};
```

### Reading JSON files

Every file of JSON that configures the engine, such as `haylen.json`, a theme, a particle effect, a skeleton or a map, is read through `core::JsonReader`, so a wrong value always fails with one kind of sentence. The sentence names the file, the path of the key and what the value needs, and shows the value that was given, such as `The key "emitter.rate" of "effects/fire.json" needs a number, not "fast".`. A mistake of syntax names its line and column, since `JsonReader::parse` reads the text through `core::JsonValidator`. A document that is no file is named by what it is, such as the table that a script hands `ui.addTheme`, which `JsonReader::fromTable` names, or the answer of native code, which `JsonReader::fromSubject` names. The glTF reader is the one exception, since it names each value by the glTF object that holds it, such as the node 3. Plugins of C++ read their own files the same way.

```cpp
const haylen::core::Json document = haylen::core::JsonReader::parse(text, "effects/fire.json");
const haylen::core::JsonReader effect(document, "effects/fire.json");
const haylen::core::JsonReader emitter = effect.at("emitter").requireObject({"rate", "tint", "size"});
const float rate = emitter.at("rate").readFloat();
const haylen::math::Color tint = emitter.at("tint").readColor();
const haylen::math::Vec2 size = emitter.at("size").readVec2();
```

The other helpers that the engine shares live in the core too: `core::Fnv1a` is the one hash of the keys of caches and of the checksums that find damage in saved files, `core::Utf8::toValid` turns any bytes into the UTF-8 that the APIs of the systems take, and `core::WideText` converts to and from the UTF-16 text of Windows, for the platform of Windows and the devices of Direct3D alike.

### Entries from other languages

Code of other languages calls into the engine through entries: the JNI functions that the Java side of Android calls, the Objective-C methods and blocks that UIKit, AppKit, Metal and the native parts of plugins call on the Apple platforms, the functions that the page calls on the web, the C functions that native libraries export and the callbacks that C libraries and systems call, such as the main callbacks of SDL, the data callback of miniaudio, the callbacks of Box2D, HarfBuzz, WebGPU and Vulkan, the window procedure of Windows and the signals of D-Bus. A C++ exception that left one of them would cross a language that cannot carry it and end the process without a report. So every entry runs its C++ through `platform::BoundaryGuard` of `engine/src/platform/BoundaryGuard.hpp`, the one guard of the entries. The guard runs the body, and a failure becomes an engine error in the log, which names the entry and gives the reason, while the caller goes on. An entry that answers a value names the value that its caller reads as a failure, such as `JNI_ERR` for `JNI_OnLoad`, `nil` for the method of a plugin that opens a stream or `-1` for a request of the editor of the page.

The body of a function with C linkage is one call of its class through the guard, with the name of the function, so the work of an entry lives in its class and the log names the function that failed:

```cpp
extern "C" {

EMSCRIPTEN_KEEPALIVE void haylen_web_theme(int dark) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::Theme::report(dark != 0); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeBack(JNIEnv*, jclass) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::Keys::receiveBack(); });
}
}
```

A callback is a static member function of its class, never a lambda, and its whole body runs through the guard, so every way out of it is guarded. The callbacks of a realtime thread, such as those of the audio device and of the sounds and effects it mixes, run through `BoundaryGuard::runRealtime`, which neither allocates nor locks: it keeps the first failure in a fixed record and counts the ones that follow, and the engine logs them at the start of the next frame with `BoundaryGuard::reportRealtime`. A handler of a fatal signal is the one callback without the guard, since it runs only what a signal handler may run, and so are the hooks that libraries of C++ call, such as Jolt Physics, which carry exceptions themselves.

```cpp
ma_result StreamSource::getCursor(ma_data_source* source, ma_uint64* cursor) {
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        *cursor = static_cast<StreamSource*>(source)->framesRead.load(std::memory_order_relaxed);
        return MA_SUCCESS;
    });
}
```

The JNI functions live in `engine/src/runtime/android/JniExports.cpp`, and the calls into Java, `Call*Method` and `NewObject`, in `Jni.cpp` alone. In Objective-C, a method or a block that the system or a plugin calls reaches the C++ of the engine through the guard, or only through functions that throw nothing and say so with `noexcept`, such as `apple::Presenter::getTopmost`, and the guard names the method by its selector, such as `-[HaylenPluginContext emit:payload:options:]`. A block that outlives the call, such as a handler that the bridge keeps, is made outside the lambda of the guard, since a block made inside it keeps the references of the lambda to the parameters of the method, which are gone once the method returns. The tests `BoundaryEntriesTest` of `tools/tests/repository/test_boundary_entries.py` fail on a function with C linkage whose body does not forward through the guard or makes more than one call, on a callback whose signature only a C interface passes, such as one with the `void*` of user data, whose body does not run through the guard, on a lambda handed to a C interface, on a JNI function outside the file of the exports and on a call into Java outside the pieces of JNI.

### The error screen

Every protected call of the engine runs with the message handler of `lua::Runtime`. The handler reads the stack of the failing coroutine with `lua_getstack` and `lua_getinfo` and `lua::ErrorReader` turns the error into a `core::AppError`: the message, the script position that Lua put in front of it, and the frames from the innermost call outward. Each frame has its source, line, kind (script, native or main chunk) and function name as Lua describes it.

- A function reads the way the calling code names it, such as `global 'error'`, `upvalue 'spawn'` or `method 'hit'`, and a main chunk reads `main chunk`.
- A Lua function without a name, such as a callback that native code calls, reads `function <file:line>`, with the line where it is defined. A native function without a name reads `?`.
- A stack deeper than 21 levels keeps its innermost 10 and its outermost 11 around one frame that reads `... N levels skipped`. So a runaway recursion reports quickly.
- The handler leaves out the levels that belong to the engine: the native function of `Runtime::protectedRun` and the body of engine tasks.

Varn hands every failure that no caller receives to the one handler of `async.onFailure`. `lua::Environment` sets that handler before any app code runs. The [Lua guide](lua.md#failures-nobody-hears) lists these failures. Among them, the rejections of promises that nothing awaited or caught reach the handler with the kind `rejection`, and the engine reports them with a message that says so. A to-be-closed variable of a cancelled task fails after its stack is gone, so its error comes without frames.

The failed stack of such a failure is gone by the time the handler runs. So the engine builds the frames from the list of frames that comes with the error, which holds the fields that `lua_getinfo` fills for each level, without the native entry of Varn that ran the task or the callback. A task error shows the stack of the task only. Both paths build their frames with the same code of `lua::Runtime`, so the frames of a task read exactly like those of a protected call. Varn keeps the innermost 32 and the outermost 32 levels of a stack deeper than 64, around one frame that counts the levels it left out, which becomes the same `... N levels skipped` frame.

`Error::getTraceback` renders the frames as aligned columns without tab characters, and `Error::toJson` adds the frames as a list for the web page.

The class `core::ErrorScreen` draws the error with the renderer alone, so it works even when the UI is what failed. It shows the name and version of the app, the platform and the version of the engine, the message wrapped to the safe area, the file and line, the lines around the error line when the error points into a file of the package, and the stack. The [Lua guide](lua.md#using-the-error-screen) describes its buttons, keys and scrolling. Gamepads reach the screen through `ErrorScreen::update` once per frame, and TV remotes also send arrow keys and Enter. In development, a hint says whether saving a fix resumes the app or restarts it. The log receives the same report that the clipboard does. The UI does not draw while the screen shows, so the screen hands screen readers a tree of its own while the platform or the app wants one: a dialog with the title as a heading, the details, the message, the file and line, the excerpt and the stack as texts, and its buttons. The actions that screen readers ask for reach `ErrorScreen::update` before the plugins start their frame, so they press and focus the buttons as a click and the directional pad do.

A plugin replaces the error screen through the registry `haylen.core.ErrorScreens` of the [plugin contract](../reference/contract.md), such as a screen in the art of a studio or one that sends the report to a server of the app. The screen that a plugin adds last shows each error in place of the screen of the engine. It receives `show` with the message, the file and line, the stack, the whole report, the phase and whether the app can go back or close, then `update` in each frame and `render` in each frame that draws, where it draws through `haylen.graphics2d.Canvases2D`, and `hide` once the error leaves. It hears the input through `haylen.input.Filters`, copies the report through `haylen.platform.Clipboard`, and `perform` of the registry restarts the app, goes back to it or closes it. A screen that leaves while it shows hands the error to the screen added before it, and a screen whose function fails hides, so the screen of the engine shows the rest of that error, with the failure in the log.

```cpp
class StudioErrorScreen final : public haylen::core::ErrorScreenProvider {
  public:
    void show(const haylen::core::ErrorScreenClient::Error& stopped) override {
        report = std::string(stopped.report);
    }
    void update() override {}
    void render() override {
        // Draw the report through haylen.graphics2d.Canvases2D.
    }
    void hide() noexcept override {
        report.clear();
    }

  private:
    std::string report;
};

// In the start of the plugin, with the client of haylen.core.ErrorScreens that it requires.
const HaylenHandle handle = screens.add(studioScreen.getClient(), owner);
```

### Outputs on other displays

The app runs in one window, with one engine and one Lua state, and it shows more on other displays through outputs, which `platform::Outputs` owns. An output opens on the platform through the service `haylen.platform.Outputs` of the plugin contract, which answers at once with the reason when the platform cannot show it, and the engine then ends the output in the next frame. It opens a window of SDL on the display on desktops, a window in the scene of an external display on iPhones and iPads, a `Presentation` of the display manager on Android and a window of the browser on the screen on the web. The platform announces every change of the output with `Event::Type::OutputChanged` and its number. On the frame thread the engine reads the report of the output, a surface with the size of its drawable or an ending, and keeps the GPU device in step. The call `gpu::Device::addSurface` makes a swapchain on the surface of a new output, and `resizeSurface` follows its size. The call `removeSurface` lets it go when it hides or closes, before the platform closes the window that showed it. So the frame thread alone touches the GPU, and one device draws the window and every output.

Each output has a render target of the size of its drawable, which the app draws into with any canvas during the frame. Before the frame ends, the engine hands the target of every output that shows to `graphics::FrameComposer::present`, and the composer draws each one into the swapchain of its surface after the pass of the window, as large as it fits, with the copy of the filter program. The presentations of a frame reuse their storage, so a frame that presents what the frame before presented allocates nothing. The pointer over the window of an output reaches the engine as an event with the number of the output, which `Outputs` publishes as `outputInput` instead of handing it to the input of the window.

A plugin may also provide a display of its own, such as the car display of CarPlay, which the `ProvidedDisplays` of the process keeps for the whole process with its surface, through its `add`, `update`, `remove`, `setForeground` and `postInput` and the service `haylen.platform.Displays` of the contract, and which the `platform::Displays` of each engine lists after the displays of the system. What a plugin changes reaches the running engine as `DisplaysChanged` in its next platform stage, which `Displays::refresh` and `Outputs::followDisplays` handle like a report of the platform: an output of such a display shows on the surface of the display without opening on the platform, on the surface that `prepareSurface` of `haylen.platform.Outputs` makes for the GPU device where the platform needs one, such as another drawable of the context of OpenGL ES on Android, follows its size, hides while the display is in the background and ends when the display goes away. The input of the display reaches `input::Input` tagged with the id of the display in `Event::display`, so the listeners of the input hear it, its keys join the keyboard and its pointer keeps the points of its display. A window in the background leaves the app inactive instead of in the background while such a display shows.

## Threads and async

The frame thread owns the GPU, the Lua state, scenes, UI, audio control and physics. It never blocks. Between two frames the frame thread of an Apple app, the main thread, waits in the run loop of AppKit or UIKit until the display link, a timer or an event wakes it, so the system and its tools, such as XCUITest, see the app idle there.

A job reads what it was given and hands its result back, and the frame thread makes the change. A call from another thread that adds, moves, changes or destroys a node, that changes a render world of 3D, or that makes, changes or reads a texture, a render target or a buffer of the GPU, throws `std::logic_error` with a sentence that says so, before it touches anything. The class `core::FrameThread` of `haylen/core/FrameThread.hpp` is the one check behind all of them, and a plugin that keeps state for the frame thread alone asks it the same way:

```cpp
#include "haylen/core/FrameThread.hpp"

void Flock::setTarget(haylen::math::Vec3 value) {
    haylen::core::FrameThread::check("The flocks of a scene change");
    target = value;
}
```

A job may read the world state of nodes that are up to date, as the jobs of a frame do. A read that would first bring a changed tree up to date changes the tree, so it throws there too.

`JobSystem`, reached with `engine.getJobs()`, owns the Varn scheduler with its worker pools and its event loop, and runs tasks in the background on it. The HTTP clients, the WebSockets of `haylen.net` and the Varn runtime of the Lua state, which the script plugin makes, run on the same scheduler. It is the one scheduler of the engine. The development session is the one other owner of an event loop: its connection to the development server keeps a `JobSystem` of its own with one worker in each pool, which starts only for the lookup of the host of the server, and which exists only while a session exists, so shipped apps have none. The reason is that the Lua debugger halts the app inside a callback of the event loop of the engine, such as a timer, and a loop cannot run again from inside one of its own callbacks. During a halt the debugger runs the loop of the session alone, so the editor still talks to the app while no timer, promise or socket of the app runs. The player runs that loop in every frame and between two engines, so the connection outlives every restart of the app.

| Method | Where the work runs |
| --- | --- |
| `schedule(work, options)` | A pool of Varn's scheduler, the `taskPool()` for CPU work or the `ioPool()` for work that blocks, such as reading files, as `options.pool` names. It returns a `core::TaskHandle`. |
| `postToFrame(work, owner)` | The frame thread, during the next poll of the event loop, unless the owner ended by then. |
| `run(work, completion, options)` | `work` on a pool, then `completion` on the frame thread with a `JobSystem::Result` that holds the value or the error message, unless the owner of the options ended by then. |
| `parallelFor(begin, end, grainSize, body)` | Splits the range into chunks, which task pool workers and the calling thread take one at a time. The caller may be the frame thread or a task. It runs every chunk that no worker started, so it never waits behind unrelated work queued on the pool, such as a navigation mesh that builds in the background. It returns when every chunk is done and throws the first failure again. Its body is a `core::FunctionRef`, so the call allocates nothing. |

The options of `schedule` and `run` are `JobSystem::Options`:

- `after`: the handles of the tasks that must finish first. A task starts once they all finished, done, cancelled or failed, so dependencies set the order, and a task that needs the outcome of another reads it from its handle with `getState`.
- `owner`: a `core::Lifetime`. A task whose owner ended before a thread took it never runs and ends as cancelled, and the completion of `run` never reaches an owner that ended.
- `pool`: `JobSystem::Pool::Task` or `JobSystem::Pool::Io`.

A `TaskHandle` is a counted reference, and copying it allocates nothing. Its `getState` answers `Waiting`, `Ready`, `Running`, `Done`, `Cancelled` or `Failed`, `isDone` tells whether the task finished in any way, and `wait` returns once it finished. A wait runs the task on the calling thread when no worker started it yet, and first the tasks it runs after that no worker started, so it never waits behind other work and works on a page, which runs no worker. A handle may outlive its job system.

The work of a task is a `core::InplaceFunction`, a function that keeps its callable inside itself. Work whose captures fit its room of 64 bytes, such as a pointer and a few values, schedules without allocating once the job system warmed up, since the records of finished tasks, the room of their dependencies and the workers that the pools started all serve again. The job system keeps the ready tasks of each pool in a queue of its own, and the pool holds at most one runner of that queue at a time, which takes the next task and hands the pool the next runner while tasks still wait. A wait takes the task it runs out of the queue, so a task goes back to the store once it finished, whether a worker or a wait ran it, and workers that a busy machine holds back never make a frame keep more than the tasks it holds itself. The task pool starts a worker for each core with the job system and keeps them all for its life, so a frame never starts a thread, even one that finds every worker busy or comes after a quiet time. The I/O pool, whose work belongs to loading, starts a worker only when a task waits while every worker it started is busy, and retires a worker that stayed idle for the keep-alive of Varn. Larger work takes one allocation of its own. `JobSystemTest.SchedulingWaitingAndParallelForAllocateNothingOnceWarm` checks it, `JobSystemTest.FramesAllocateNothingOnceWarmWhileNoWorkerRuns` checks it while no worker gets to run, and `JobSystemTest.AFrameWhoseWorkersAreBusyStartsNoThread` checks it while every worker is busy.

A plugin of the process that provides `haylen.core.Executor` gives the job system of every engine of the process the threads that run its jobs, as [scopes](plugins.md#scopes) shows. Each runner of a ready queue is then a turn of the executor, which a thread of the executor runs and releases, the task pool counts the threads that the executor reports, and the stop of the job system waits until the executor released every turn. The scheduler of Varn then keeps its pools only for the work of Varn itself, such as the lookups of host names, with workers that start as that work needs them. `JobSystemTest.RunsItsJobsOnTheThreadsOfAnExecutor` checks it.

```cpp
#include <algorithm>
#include <array>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/TaskHandle.hpp"

void buildLevel(haylen::core::Engine& engine, std::vector<float>& heights, std::vector<float>& normals) {
    haylen::core::JobSystem& jobs = engine.getJobs();
    const haylen::core::TaskHandle terrain = jobs.schedule([&heights] { std::fill(heights.begin(), heights.end(), 1.0F); });

    // The normals read the heights, so they run after the terrain.
    const std::array<haylen::core::TaskHandle, 1> after{terrain};
    const haylen::core::TaskHandle shading = jobs.schedule([&heights, &normals] { normals.assign(heights.size(), 0.0F); }, {.after = after});
    shading.wait();
}
```

An exception never escapes a task. The job system hands it to the frame thread, where it becomes an engine error, and the task ends as failed.

A `core::SerialQueue` runs work on one pool one at a time, in the order it was posted, from any thread, so operations on the same files never overlap and reach the disk in order. Each work it posts is a task that runs after the one posted before it. A work that fails does not stop the ones after it, and its failure reaches the frame thread as an engine error. Its `drain` returns once everything posted finished, running on the calling thread the work that no worker started, and hands back a failure that the frame thread did not report yet. The user storage runs every asynchronous operation of the storage, of C++ and of `haylen.storage` alike, on a serial queue of the I/O pool, and the storage plugin drains it when it stops, so a save started just before the app quits still reaches the disk.

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/storage/UserStorage.hpp"

void saveTwice(haylen::core::Engine& engine, haylen::core::SerialQueue& saves) {
    haylen::storage::UserStorage& storage = engine.getStorage();
    saves.post([&storage] { storage.writeText("progress.txt", "Level 1"); });

    // The second write starts once the first one finished, so the file ends with it.
    saves.post([&storage] { storage.writeText("progress.txt", "Level 2"); });
}
```

While a trace records, a job runs with the `TraceRecorder` of the trace as the recorder of its thread, and so does the frame thread. A `debug::TraceSpan` records into the recorder of its thread for as long as it lives, named by what it does and to what, such as `decode sprites/hero.png`, and records nothing on a thread without one. A job and a trace span begin their span when they start and end it when they finish, so a trace written in between, such as one that the app stops once a job handed it its result, holds the span as begun. The package names each whole read with a span, and the asset manager names the decode and the creation of each asset. So the [traces](../lua-api/debug.md#traces) show each load by its file and its steps.

These parts of the engine use the pools:

- The asset manager decodes images, sounds and maps on the task pool, and creates their GPU objects on the frame thread within the upload budget of each frame. An asset that streams, such as a streamed sound, opens a reader of its file and reads its header on the I/O pool.
- The renderer and the particle emitters use `parallelFor` to convert sprites and update particles, and so do physics fluids and ray batches.
- Physics worlds of the backend `box2d` with more than one thread post the tasks of each Box2D step to the task pool through `box2d::StepTasks2D`. The frame thread runs the chunks that no worker took yet, the way `parallelFor` does.
- The 3D animation, the 3D nodes and the 3D crowds use `parallelFor`, which also runs inside the tasks of a frame graph.
- Worlds of 3D physics of the backend `jolt` post the jobs of a parallel step to the task pool through `physics3d::jolt::StepJobs`, the job system of Jolt over `JobSystem`, and the thread that steps the world runs every job that no worker started. The shapes of `Physics3DPlugin::createShapeAsync` build on the task pool, and the rays of `World::raycastBatchAsync` are cast there in parallel.
- Navigation meshes and volumes of 3D build with Recast on the task pool through `NavMesh3D::buildAsync` and `NavVolume3D::buildAsync`, and `NavVolume3D::findPathAsync` searches there.
- The 3D graphics plugin reads the index of the shader packages of 3D on the I/O pool, and the queue of preparations of `graphics::Device` decodes and prepares their programs on the task pool.

3D asks nothing else of Varn. Every asynchronous call of 3D in C++ hands its result to a callback on the frame thread, which the Lua layer settles as a `lua::Promise`, and its bulk data travels in the float buffers and data views of the [collections](../lua-api/collections.md).

Lua has a single state, so Lua code never runs on worker threads. Slow engine operations return a Varn promise that a task awaits, and long Lua computations run as `haylen.jobs` coroutines that share a time budget each frame.

Other threads hand their results to the frame thread:

- Native bridge handlers and the services of the system, such as the clipboard and the fullscreen of a page, may answer from any thread. They hand their results to thread-safe queues that the frame thread drains at the start of the next frame.
- External textures take frames from any thread into a slot of the newest frame, which the frame thread swaps out under a lock. Audio streams take samples from any thread into a ring that the thread that mixes reads without a lock.
- Each voice of a streamed sound decodes on the I/O pool, in fills that the mixer posts from the frame thread, into a ring of decoded frames that the thread that mixes reads without a lock. So the thread that mixes never reads a package, decrypts or waits.
- Log listeners receive lines on whatever thread wrote them.

Code on the frame thread never iterates a container while the loop body can run Lua or a user callback. It copies the container first, into storage it reuses, the way `ui::Ui` copies the mounted GUIs whose events it delivers. Or it reaches the elements by index up to the count they had before the loop, the way `Engine::frame` reaches the plugins, whose registry only grows while the app runs.

The engine creates some static objects with `new` and never destroys them. Among them are the log listeners, the object counters and their registry, the default options and empty values that methods hand out, the state of the process that `platform::Player` keeps, and the platform state behind the bridge, native calls and text input. The reason is that a process can end with an `exit()` on a thread other than the frame thread, as the iOS simulator does on a background queue when its render server dies. `exit()` runs the destructors of static objects on that thread while the frame thread still logs, counts objects and plays the app.

The web build has a single thread, like Varn. The poll of the event loop runs the pool jobs posted since the last frame, a wait runs the tasks it waits for on the frame thread, and `JobSystem::parallelFor` runs the whole range on the calling thread. So the page needs neither `SharedArrayBuffer` nor cross-origin isolation headers.

## What the base costs

The frame loop reuses its storage. So a steady frame with scenes, timers and tweens allocates nothing in C++, which `EngineTest.SteadyFramesAllocateNothing` checks, and only scripts allocate, through the allocator of Lua.

The command `haylen engine bench --suite core` builds `haylen-core-benchmark` in Release and times the base of the engine on the headless platform. These are the average milliseconds of each measurement on an Apple M5 Pro, the middle of three runs. The machine was loaded by other work, so they are a ceiling.

| Measurement | Milliseconds |
| --- | --- |
| A frame of an app at rest | 0.034 |
| A frame of an app with a Lua scene that updates | 0.039 |
| 1000 emits of an event to 100 C++ listeners | 0.42 |
| 1000 emits of an event from Lua to 100 Lua listeners | 4.1 |
| 1000 emits of an event from C++ to 100 Lua listeners | 5.3 |
| 1000 emits of a signal to 100 Lua listeners | 4.1 |
| 1000 owners, each with a listener, a timer and a tween, created and ended | 9.3 |
| An update of 10000 timers that wait | 0.040 |
| An update of 10000 timers that fire every frame | 0.58 |
| An update of 10000 tweens of native values | 0.33 |
| A frame with 1000 tweens of Lua tables | 0.16 |
| A frame with 1000 tweens of Lua tables that a scene owns | 0.20 |
| 1000 jobs from the frame thread to a worker and back | 5.4 |
| `parallelFor` over a million values | 0.080 |
| 1000 JSON assets loaded in the background, with the frames that wait for them | 12.2 |
| 1000 JSON assets loaded on the frame thread | 3.9 |

Due timers fire from a heap. So an update grows with the timers that fire, not with every timer that the scheduler holds. An owner hands its process mode once per frame to everything it owns, so the tweens of a scene cost about what tweens without an owner cost.

## Resource ownership

One `Engine` owns every service of one running app: the job system with the Varn scheduler, the graphics device, audio, user storage, the bridge, the system, the renderer, assets, scenes and plugins, among them the script plugin of a Lua app with the Varn runtime and its Lua state on that scheduler. Restarting an app destroys the engine and creates a new one.

One engine runs the window of the process at a time, the engine that the player made. Other engines run inside it as [embedded apps](../platform/embedded-apps.md), each with its own services, Lua state, jobs and storage over a surface that the engine of the window gives. An embedded engine draws through the GPU device of the engine of the window into one of its textures, plays its sound through a voice of its mixer, and reaches only the services of the process that every app shares, since `platform::EmbeddedScope` withholds from its registry the services that belong to the window, such as the window, the native views, the links and the audio output. Its frames run inside the frames of the engine of the window, on the same frame thread, and the events and the engine parts of the plugins of the process reach only the engine of the window.

The engine holds the start of an app through `Engine::getStartHolds`, a `core::StartHolds`, while the content it needs to start downloads behind the update screen. A hold names an owner, whose end lets the app start, the reason it waits, and a bound in seconds, or 0 for none. A hold whose bound passes lets the app start and logs its reason, so a hold that never ends never keeps an app from starting without a word. The app starts in the first frame after the last hold ends or passes its bound. A plugin holds the start through the service `haylen.core.StartHolds`, from its start, since the app starts right after its plugins. Scripts run only once the app starts, so no Lua function holds the start.

```cpp
auto download = std::make_shared<haylen::core::LifetimeSource>();
engine.getStartHolds().hold({.owner = download->getLifetime(), .seconds = 30.0, .reason = "the catalog of the store"});
// The app starts once the download lets the source go, or after 30 seconds.
```

### Shutting down

The engine shuts down in a fixed order:

1. It publishes `AppStopping`, whose listeners of the app hear it before the scenes plugin clears the scene stack, which also unloads a scene that is still loading and the preloaded scenes.
2. It stops the application, and stops the plugins in reverse order of registration. The script plugin of a Lua app stops before the plugins of the engine that it builds on. It stops the autoloads, closes the scenes that are left and then ends every owner of the scripts, with everything that scripts registered without an owner, while the Lua state and every plugin under it still run.
3. It cancels pending asset callbacks, and closes the bridge and the system. The timers, tweens and scenes plugins dropped their timers, tweens and scenes as they stopped, and they start none from then on, and the input plugin dropped the listeners of the input and stopped the motion sensors of the gamepads.
4. It stops the job system, which cancels the tasks that no worker started and lets go of what they hold, stops the scheduler and joins the worker pools.
5. It releases the plugins in reverse order of registration, so the script plugin of a Lua app, which comes after the plugins of the engine, releases its modules and closes the Lua state while the plugins of the engine, audio and assets still exist.
6. Only then does it release audio, assets, the default font, the renderer and, last, the graphics device.

So a plugin releases every Lua value it holds in `stop`, because the Lua state is gone by the time the plugins of the engine are destroyed.

### GPU objects

GPU objects are created only on the frame thread, through `graphics::Device` (`createTexture`, `createDynamicTexture`, `createDynamicDistanceTexture`, `createRenderTarget`, `replaceTexture`) and the renderer. The work of an image before it becomes a texture runs on a worker thread through `graphics::TextureImage`, whose `decode` and `prepare` bleed its colors, make its mipmaps and bring an image of Display P3 to half floats of sRGB, so `createTexture` of a prepared image only hands its pixels to the GPU. Texture and render target handles share their resource. When the last handle dies, on any thread, the resource hands its GPU objects to the `ResourceGraveyard` in `engine/src/graphics/ResourceGraveyard.hpp`. `Device::collectGarbage()` then destroys them on the frame thread after the frame is submitted, so no queued draw ever uses a destroyed object.

Replacing the pixels and the size of a texture with `replaceTexture` buries the old image the same way, and a dynamic texture stays dynamic. That is how the texture of an external texture follows a new frame size under every handle. Dynamic textures, such as the atlases of fonts and of the UI and the textures of external textures, otherwise change in place. `updateTexture` takes every pixel of a texture with the region that changed, the whole texture when it names none, and keeps the pixels of that region. A texture that changes several times before an upload keeps the smallest region that holds every change, from its last pixels. The frame composer sends every changed texture once per frame, before its passes: `Device::gatherUploads` adds the regions that changed to the writes of the frame, one `writeImages` call hands them all to the GPU device, with those of the embedded apps, and `Device::finishUploads` makes the mip levels that the GPU makes. Each device copies only those pixels through upload memory of its own into the images. So the atlas of a font sends only the region of the glyphs that the draws of a frame added, a page of the vector atlas the region of its new rasters and the shadow atlas of the lights only the rows of the lights of the frame.

The GPU device keeps the objects of each kind in a pool, which `gpu::Device::readPools` reports with how many objects it holds and the room it has. The pools of the real devices grow as the app makes objects, while `gpu::NullDevice` of the headless platform bounds its pools with the sizes it declares in `engine/src/gpu/NullDevice.hpp`, so the tests catch an app or a renderer that makes objects without end.

| Pool | Size | Bounds |
| --- | --- | --- |
| `images` | 4096 | Textures and render targets alive at once. |
| `buffers` | 4096 | Baked static sprite batches and draw buffers. |
| `programs` | 512 | Shader programs, those of the renderer and those of custom shaders. |
| `pipelines` | 2048 | Pipelines, one per program, blend mode and kind of target. |

Going past a bound of the headless platform throws an error that names it, such as `The graphics device has no room for another texture. At most 4096 textures and render targets can exist at once.`, and the app stops on the error screen.

### Assets and Lua values

Assets live while something holds them, a preload group included. The asset manager keeps only weak references. On a `LowMemory` event it drops the entries of released assets before the `lowMemory` signal reaches the app.

C++ code that keeps a Lua value alive uses `lua::Reference`. Userdata keep their Lua callbacks in a table stored as their user value, so a callback that refers back to its owner never keeps it alive forever.

### Scenes and tasks

Scenes own what they create. The `SceneManager` drives every change as one pipeline of phases, start, load, cover, hold and reveal, and every scene through the states of `core::Scene::State`, from its `load` with a `core::SceneLoad` to its `unload`, as the [lifecycle guide](lifecycle.md#scene-lifecycle) describes.

When a scene unloads, its `Lifetime` and its `ConnectionScope` end in C++. In Lua, `lua::Owners` releases everything that the scene table owns: first the tasks of its load hook and the tasks of `haylen.spawn` that it owns, so none of its code resumes, then its GUIs, listeners, timers and tweens.

A `lua::Task` runs a Lua function in a coroutine of its own and cancels it through Varn, the way `task.cancel()` cancels a task of `async.spawn`. No promise resumes the coroutine again, and Varn closes it, which runs its to-be-closed variables. That happens at once when the task waits, and right after its next await when the task cancels itself. A job of `haylen.jobs` that waits for anything but `jobs.checkpoint` ends the same way.

## App packages

An app package is a folder or a `.zip` file with `haylen.json`, the Lua modules under `source/` with `source/main.lua` as the entry point, and the assets under `content/`. For every plugin that `haylen.json` lists, it also holds `plugins/<id>/plugin.json` with the Lua modules of the plugin under `plugins/<id>/source/`. Nothing else in the folder belongs to the package, so the native sources, notes and build files of an app can sit next to it. The [Lua guide](lua.md#the-app-package) describes its layout, and [`haylen.config`](../lua-api/haylen.md#haylenconfig) lists every field of `haylen.json`.

The class `io::Package`, in `haylen/io/Package.hpp`, is the view of a package. It is read-only and safe to use from several threads.

- `Package::open` opens a folder or a zip file. A zip file stays on disk and reads each entry when it is asked for. A zip file with an entry whose name is not a relative path with forward slashes, such as `./haylen.json` or `content\hero.png`, fails to open with a sentence that names the entry, since such an entry could never be read.
- `Package::openZip` also takes the bytes of a zip file.
- `io::MemoryPackage`, in `haylen/io/MemoryPackage.hpp`, holds files in memory that can be replaced while the app runs, which is what a browser editor uses.

Paths are relative and normalized, and a path that is absolute or leaves the root of the package throws.

- The methods `readAsset`, `openAssetReader`, `assetExists` and `listAssets` take paths relative to `content/`, which is how every asset path in the engine works, paths under the prefix `@<id>/` of the content of a plugin, which `Path::asset` turns into `plugins/<id>/content/`, or the address of a file of a [file system of a plugin](#file-systems-of-plugins), and `require` reads modules from `source/`.
- The method `getFileSize` returns the size of a file. `openReader` returns an `io::PackageReader` that reads any range of the file and that several threads may share, and `readRange` reads one range. So files of any size stream in bounded memory.
- The method `read` returns a whole file of at most `Package::kMaxReadSize` bytes and throws for a larger one, and `readRange` throws for a longer range the same way.

`Path::kAppConfigFile`, `Path::kSourceDirectory`, `Path::kContentDirectory` and `Path::kPluginsDirectory` in `haylen/io/Path.hpp` name the entries, and `Path::plugin(id, relative)` builds the path of a file of a plugin. The method `core::AppConfig::fromPackage` reads the `haylen.json` of a package and checks that every plugin it lists has its `plugin.json` there.

Each app finds its package in a place that depends on the platform.

| Platform | Where the package is |
| --- | --- |
| Desktop player | The folder or zip file named on the command line, as in `haylen --dev samples/games/tiny-island`. |
| Windows and Linux apps | `app/` next to the executable, whose entries the build links to the package folder, or `app.zip` in the same place. |
| macOS, iOS and tvOS apps | `app/` in the bundle resources, or `app.zip` in the same folder. |
| Web | The zip file that the page of the web template hands over at run time, a zip file that the page names by URL, or `/app` in the virtual file system for C++ apps that preload it at build time. |
| Android | `app/` inside the assets of the APK, with `haylen-package-index.json` listing its files, because Android cannot list asset folders recursively. |

The [distribution guide](../tools/distribution.md) explains how the backend of each target puts the package, or its protected release, into the project that it generates, and the [embedding guide](../tools/embedding.md) how `haylen_add_app` ships it with the binary of an app.

### Mounted packages

A plugin mounts a package of its own over the package of the app through the service `haylen.io.Mounts` of the plugin contract, such as a mod or the content that a user made. The plugin implements the interface `haylen.io.Package`, which lists, checks and opens its files, and `Mounts.add` takes it with a name and an owner, or the owner 0 for a mount that stays until the plugin removes it. The engine reads every file from the package mounted last that holds it, then from the packages mounted before it and then from the package of the app, so a mounted `content/textures/hero.png` covers the hero of the app. Listings merge every package. A file that a mounted package covers is never Lua bytecode, so a mod runs its Lua modules only as text. The mount ends with `Mounts.remove` or with its owner, and the engine releases the package once no read reaches it anymore. A mount covers the files that the app reads after it, so an asset that already loaded keeps what it read, and a plugin mounts its packages before the scene that uses them loads.

```cpp
class ModsPlugin final : public core::Plugin, public io::PackageProvider {
  public:
    void define(core::PluginDefinition& definition) override {
        definition.setId("mods");
    }

    void start(core::Engine& engine) override {
        mounts = engine.getClient<io::MountsClient>();
        mount = mounts.add("castle-mod", getClient(), 0);
    }

    void stop(core::Engine&) override {
        mounts.remove(mount);
    }

  private:
    void list(std::string_view directory, HaylenSink files) override;
    [[nodiscard]] bool exists(std::string_view path) override;
    [[nodiscard]] std::uint64_t getSize(std::string_view path) override;
    [[nodiscard]] io::PackageReaderClient open(std::string_view path) override;
    void release() noexcept override {}

    io::MountsClient mounts;
    HaylenHandle mount = 0;
};
```

### File systems of plugins

A plugin mounts a file system for the addresses of a scheme through the service `haylen.io.FileSystems` of the plugin contract, such as a file that the person picked on Android by its `content://` address, a file of Apple platforms that a security-scoped URL opens or a file handle of the browser. A file system implements the same interface `haylen.io.Package`, and every asset load and every read of the files of the app takes its address in place of a path, so `graphics.loadTexture('picked://shots/12')` loads the picture through the plugin. The engine hands the file system each address as the app wrote it, since only the file system knows what it means, and reads the file through the readers that the file system opens, so no whole file crosses as bytes. An address is a scheme of lowercase letters, digits, `+`, `-` and `.` that starts with a letter, followed by `://`, and one file system reads each scheme. The file of an address is never content that the content manager downloads, and an address whose scheme no file system reads fails as a missing file. The engine itself mounts the schemes `http` and `https`, whose files come from a server in ranges through a cache in the storage of the app, so only an asynchronous load, such as `assets.loadAsync('https://example.com/cover.png')`, reads them, and a load on the frame thread fails with a sentence that names the asynchronous function. A file system that cannot wait for its source, such as one of the network on a page, answers the result `waiting` of the plugin contract, and an asynchronous load then opens the file again in a later frame or reads on from where it stopped once its reader has more bytes, within 30 seconds of each wait, as [remote sounds](../audio/audio.md#remote-sounds) describes for audio.

```cpp
void PickerPlugin::start(core::Engine& engine) {
    fileSystems = engine.getClient<io::FileSystemsClient>();
    fileSystem = fileSystems.add("picked", getClient(), 0);
}
```

## The web runtime

The web build is the same runtime, controlled by the page. The files `engine/platform/web/haylen-runtime.js`, the engine side, and `engine/platform/web/haylen-page.js`, the page side, are linked as pre-js files. Each is made of classes with the `Haylen` prefix and one line that installs them: the engine side as `Module.haylenRuntime`, the one object that the engine calls, and the page side as `Module.haylenPage`, which writes the API of `Module.haylen` that a browser editor uses to run apps without reloading the page. The engine side only reads the options that the page sets in `Module.haylen`, so no name there has two writers. In the Worker mode the module runs in a dedicated worker through the [worker layer](#the-worker-layer), and the page loads the page side alone, as [hosting the runtime](../tools/build.md#hosting-the-runtime) describes. The page sets some of its fields before the module loads, such as the package to download and whether the app runs in development, as the [page setup](../tools/build.md#page-setup) describes. Its versioned editor contract edits the package in atomic batches, applies the changes, runs, pauses, stops, inspects and disposes of the app and runs lines of the developer console, each request with an answer, and its functions register the page side of the platform bridge and create the contexts of the web modules of plugins. Its callbacks receive the log, the errors, the starts and stops of apps, the statistics and the reports of hot reload. The [runtime API](../tools/build.md#runtime-api) lists every member.

How the runtime behaves:

- Callbacks run right after the frame that produced them, so they may call back into the runtime, even to restart the app.
- Every start creates a new `Engine` with a fresh Lua state, and the previous one is destroyed between frames.
- A script error never stops the runtime. The engine shows the error screen, and the page and the web modules of plugins receive the error with the message, the script position and the stack. The runtime then waits for the next `run` or `loadZip` of the editor, or for the restart from the error screen. On other platforms the report of the error goes to the log, to the native parts of plugins through `haylen.platform.NativeCalls` and to native libraries.
- The runtime draws into `Module.canvas`, which must be a canvas element with an id, follows its size with a `ResizeObserver` and follows the density of the screen with a media query of its resolution, on the page and in the Worker mode. In the Worker mode the worker draws into it as an `OffscreenCanvas`.
- It plays audio through an `AudioWorkletNode`. The processor `haylen-audio-worklet.js` loads from the folder of the script, and the engine mixes the blocks that the processor plays on the thread of the module, the page or the worker of the Worker mode, and posts them to the processor through a `MessageChannel`, as the [audio guide](../audio/audio.md#sessions-and-interruptions) describes.
- User data lives under `/persistent`, a file system kept in IndexedDB.
- The command `haylen sdk build --target web` builds the web player of the web SDK with the devices of WebGPU and WebGL2. It draws through WebGPU, or through WebGL2 where WebGPU does not start, and a page that sets `Module.haylen.graphicsApi` to `webGpu` or `webGl2` has that API tried first, as `?graphicsApi=` of the address does on the page of the web template. The [distribution guide](../tools/distribution.md#web-loader) covers the page and the [build guide](../tools/build.md#web-builds) the web builds.

## Development and hot reload

An app runs in development when the player gets `--dev` or `--dev-server`, when a page sets `Module.haylen.development`, or when the app that launches it names a development server in the option `developmentServer` of `haylen.launch`. The [Lua guide](lua.md#hot-reload) explains what a save does to the app. This section explains how the engine does it.

**The session.** The player makes a `platform::DevelopmentSession` for the first app, which belongs to the process and outlives every engine. At launch, the session takes a snapshot of `haylen.json`, `source/`, `content/` and the `plugin.json` and `source/` of every plugin of the folder. It holds the queue of changed paths. Because the session keeps the snapshot and the queue, changes saved while the app restarts reach the next app. An app that another app launches plays with a session of its own, which connects to the server that the launch named, or with none, while the app that launched it keeps its session for its return. The launched app closes before its session ends, since its plugins hold the session.

**The parts of development.** The core of the engine holds what every app in development has: the session with its scans and its connection, the reload of assets, the restarts, the console, the statistics, the inspector window and the captures of the GPU. The Lua layer brings the rest: `engine/lua/src/development/` in `haylen::lua::development` holds everything that only a development session has, the module reload, the debugger, the execution budget and their two plugins, and `engine/lua/src/debug/` holds the bindings of `haylen.debug`. Its `lua::development::Development` is the `platform::DevelopmentSession::Extension` of the session, which the application of an app that runs Lua makes in `core::Application::prepareDevelopment` and which the session keeps, with the debugger and the execution budget, so the breakpoints live across restarts. The player calls `prepareDevelopment` for the first app of the session, and also for the empty page of a web editor, so an editor sets its log points before the first run. The execution budget is the `core::Engine::EntryObserver` of every engine of a Lua app, which the engine tells of each call of the platform into it: the start, every frame, every event, the stop and its end. `lua::development::ModuleHotReload` is the `HotReloadPlugin::Scripts` that reloads the Lua modules for the hot reload plugin, and `lua::debug::ScriptInspector` is the `debug::Inspector::Provider` that lists the values of the Lua state for the inspector of the debug plugin, which `DebugModule` gives the plugin with the memory and the named signals of the state and the console command `lua`. The inspector of the debug plugin is the `debug::TypeInspector` of the core, which lists the native objects that `DebugPlugin::watch` names under the root `objects` through their registered types and hands every other root to the provider of the scripts, so a C++ app without Lua inspects its objects too.

**The pick on the screen.** The inspector selects what the app draws through `debug::Picking`, which knows no dimension. The debug plugin owns it and hands it to the 2D renderer only in development. While a pick looks for its hit, or a selection follows its thing, every drawer of things that the app edits offers each of them with a tag, an owner and an item, and its placement: its position, rotation and scale, the transform from the space of its position to the screen and its outline on the screen. The 2D renderer takes the offers of `Renderer2D::offerPick` in the coordinates of the canvas and turns them into the coordinates of the screen through the view of the canvas, and the sprites of Lua and the nodes of `NodeTree` offer themselves through it. The Lua layer turns a tag into a Lua value through `lua::debug::PickRegistry`, where the binding of each drawer records the value of the owner of its tags with a resolver for its items, such as a tree that finds a node by its key, and `lua::debug::ScriptInspector` shows that value as the root `selected`. A drawer of 3D joins the same picking with the same tags: it turns the point of the press into a ray of its camera with `math::Ray3D::fromView` and offers the things that the ray hits. The pick shows as a GUI of the debug tools in the theme `debug`, a surface of the debug layer whose node of the kind `debugSelection`, `debug::SelectionSurface`, claims every press through the gesture arena and paints the outline of the selection and its gizmo with the painter of the UI, under a bar of modes. The `graphics::Gizmo` of `debug::SelectionOverlay`, seen through the frame of the selection with `GizmoView::flat`, edits the selection through `InspectorWindow::apply`, the path of every edit of the inspector.

**The scan.** Every half second of real time, also while the app is halted, `HotReloadPlugin` posts a scan of the folder to the I/O pool, and the scan queues the changed paths in the session. The plugin takes the queue at the start of a frame, even from the error screen. A scan ignores hidden files, backup files and files under the `source/` folders that are not Lua, and it leaves files that are still being written for the next scan.

**The module graph.** In development, `lua::development::ModuleHotReload` replaces `require` with the one of `lua::development::ModuleGraph`. The graph records, for every module of the package:

- its name, its source and its dependencies,
- the owner of what its top level registered without an owner, which the bindings take from `lua::Owners::pushDefault`,
- the values it kept with `hotReload.keep`, each with an owner of what its `create` registered,
- a `lua::development::ModuleSnapshot` of what it produced.

**A batch of changes.** A batch runs `lua::development::ModuleReloader` over the changed modules in the order they depend on each other. For each module:

1. The module runs again in a staging environment, with a staging owner.
2. `lua::development::ModuleClosures` pairs the variables that its old and new functions capture, by name, and the new functions join the old variables.
3. The new value and the new globals merge into the live ones, against the snapshot.
4. The old owner ends.

A module that fails changes nothing, and the batch goes on with the next one. Once the batch reloaded, `lua::development::ValueRemap` walks the Lua heap from the registry once and puts the new functions wherever the old ones were. The `reloaded` hooks and the `moduleReloaded` events follow, and then the first error of a module or a hook shows on the error screen.

**The web and the development server.** The runtime of the web plays every package, except a protected release, under an `io::OverlayPackage`. So the files that the page sends with `setFile` replace the files of the package that plays, and `applyChanges` queues their paths in the session of a page in development. A page in development that names a development server, and an app launched with `--dev-server <address>`, connect to it through `platform::DevelopmentConnection`. It is a `net::WebSocket` that reconnects on its own. It writes every file that the server pushes into the overlay, after it checks that the file belongs to the package, queues its path in the session, and answers with the report of the batch.

The command `haylen app run <app> --target web` serves the site with that server on the same port. The command `app run` with a device, a simulator, the emulator or this Mac launches the app with `--dev-server`. On Android the address travels as the extra `dev.haylen.developmentServer` of the launch intent, which `android::Activity::getDevelopmentServer` reads for a debuggable app, as the [distribution guide](../tools/distribution.md#development-mode) describes.

### The debugger

The `lua::development::Development` of the session owns the Lua debugger, `lua::development::Debugger`, so its editor, its breakpoints and the errors it watches outlive every app that restarts under it. The [debugger guide](../tools/debugger.md) explains what a person does with it. An editor attaches to a TCP port of `haylen app run`, and the development server carries the messages of the Debug Adapter Protocol through the development connection, as text messages of the type `debug`. On a page without a development server, the [editor contract](../tools/build.md#debugging-the-app) exchanges the same messages through the `DevelopmentSession::DebugClient` of the session. The debugger is made of these classes of `engine/lua/src/development/`:

| Class | What it does |
| --- | --- |
| `Debugger` | Handles the requests of the protocol and holds the frame thread during a halt. |
| `Tracer` | Sets the hooks of Lua, decides where the app halts and follows the steps. |
| `Breakpoints` | Indexes the breakpoints by package path and line, with their conditions, counts of hits and log messages. |
| `HaltedStack` | Lists the frames, scopes and values of a halt, or of an error whose stack it keeps, reading every value raw. |
| `Evaluation` | Runs an expression on a coroutine of its own with a time bound. |
| `ThreadWalk` | Walks the Lua heap from the registry to find every coroutine. |

**Hooks.** Lua sets its hooks per coroutine and lists no coroutine, and a new coroutine takes the hook of the one that creates it. So while nothing is watched, no coroutine has a hook, and when a breakpoint, a step, a pause or the uncaught errors filter starts a watch, `ThreadWalk` hooks every coroutine that the heap holds. A watched coroutine reports its calls and returns, and its lines only inside the functions whose lines hold a breakpoint, or everywhere while a step or a pause needs them. A coroutine that a native function resumes, such as a task of the async library after its `await`, reports the return of the function that yielded first, so it takes the hooks of its current function before its next line. When the watch ends, each coroutine drops its hook at its next event.

**Uncaught errors.** Lua calls the message handler of a protected call where an error rises, before the stack unwinds. A call of the handler of the engine, `lua::Runtime::handleMessage`, or of the tasks of Varn is an error that no protected call of the app caught, so the call hook halts there with the stack intact. A page cannot halt, so there the debugger keeps the functions and the locals of the frames in the registry instead, before the stack unwinds, until the next error, the next app or the end of the watch.

**Halts.** `DebuggerPlugin` attaches the debugger to the Lua state of each app and hands it the requests of the frame. A halt runs inside the hook, or inside `debug.breakpoint`, and loops until the editor lets the app go on: `DevelopmentSession::pumpHaltedEvents` keeps the platform responsive through `haylen.platform.Window`, the development session pumps the development connection, whose other messages wait for the end of the halt, and the requests of the editor run. The collector holds during the halt. The player hands the events that reach it during the halt to the next frame, and the SDL platform layer runs no frame during it.
