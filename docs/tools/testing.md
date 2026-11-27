# 🧪 Testing

This guide is for people who change the engine and need to prove that it works. Every capability of the engine that runs without a real graphics device or platform has GoogleTest tests, and every Lua binding is tested by running Lua through a headless engine. The guide explains how the suite is organized, how the headless host and the engine fixture work, and how to test a new binding. It also covers the command `test` with the GPU tests, the test port, the checks of the web and the UI tests, the commands `engine coverage`, `engine fuzz` and `engine format`, the test project, the tests of the tooling and continuous integration.

## Layout

The suite builds into two programs. The tests of the core of the engine live in `engine/tests/` and build into `haylen-tests`, which links no Lua. The tests that run Lua, of the bindings, the Lua modules, the runtime of the scripts, the Lua development tools, the headless player and the content tool, live in `engine/lua/tests/` with the folders of the same contexts and build into `haylen-lua-tests`. Both programs link the helpers of `engine/tests/support/`, and `haylen test` builds both and runs every test of both once.

| Path | Contents |
| --- | --- |
| `engine/tests/<module>/` | The tests of one module of the engine, such as `core/EngineTests.cpp` or `io/IoTests.cpp`. |
| `engine/tests/2d/<module>/` | The tests of the 2D modules, which follow the `2d` folders of the engine: `animation`, `graphics` (the renderer, fonts, cameras and their Lua binding), `lighting`, `navigation`, `nodes`, `particles`, `physics`, `procedural`, `spatial` and `tiled`. |
| `engine/lua/tests/<module>/` | The tests that run Lua, in the folders of the contexts they test, such as `core/` for the bindings of events, scenes, tweens and buffers, `runtime/` for the binding toolkit, its configuration and its yields, `modules/` for the reference of every module and `development/` for the reload of modules. The helpers of Lua live in `engine/lua/tests/support/`: `LuaFixture`, `LuaUiFixture`, `LuaComponentFixture`, `DebugClient` and `ContentAppFixture`. A suite that runs no Lua lives in `engine/tests/` instead, and every suite lives in one program, so the C++ tests of a module sit in `engine/tests` and its binding tests in the same folder of `engine/lua/tests`, such as `HashGridTest` in `engine/tests/2d/spatial/Spatial2DTests.cpp` and `Spatial2DLuaTest` in `engine/lua/tests/2d/spatial/Spatial2DTests.cpp`. |
| `engine/tests/3d/<module>/` | The tests of the 3D modules, which follow the `3d` folders of the engine, such as `gltf` for the reader of glTF files. |
| `engine/tests/support/` | The shared helpers in `haylen::test`, which [the engine fixture](#the-engine-fixture) lists. |
| `engine/tests/fuzz/` | The entry points of the fuzzers of the content formats, of input recordings, of MessagePack, of image placeholders, of image files, of SVG documents, of navigation meshes, of the pages of Ogg files, of TrueType and OpenType fonts, of glTF files and of BMFont files, which the option `HAYLEN_BUILD_FUZZERS` builds. |
| `engine/tests/data/app-identifiers.json` | The locations of packages, resolved paths of folders and files and addresses of launched packages and of the projects of editors, with the identifiers that an app without one takes, which the engine test `AppIdentifierTest` and the tooling test `AppIdentifierTest` both check, so the player and the tooling follow one rule. |
| `engine/tests/data/fonts/` | Subsets of open fonts, with their licenses, that keep only the characters that the text, shaping and UI tests draw: Latin serif and CFF faces, Arabic, Hebrew, Devanagari, Thai, Japanese, kana of a variable CFF2 face of Chinese and Japanese, symbols, the color emoji of a `COLR` font of version 1 with the ligatures of their sequences, and the letters of a display font in color layers of version 0. The command `pyftsubset` of fontTools makes each subset from the font of its license, outside the repository, such as `pyftsubset NotoColorEmoji-Regular.ttf --unicodes=U+1F600,U+200D --layout-features='*' --drop-tables+=SVG,vhea,vmtx`. The engine tests read no file of the samples. |
| `engine/tests/data/audio/` | Short tones made for the tests in Ogg Vorbis, in MP3 with and without the header that tells its length, and in FLAC, and `notes.ogg`, forty seconds of notes and clicks in Ogg Vorbis over many pages, which the streaming tests decode and seek through. |
| `engine/tests/data/gltf/` | The package of the glTF files of the tests in its `content/` folder, made for the project by the module `haylen_art.gltf_fixtures` of `tools/haylen_art`: a cube as a GLB file, as a `.gltf` file with files beside it and with `data:` URIs, a cylinder, an icosphere, a hierarchy, a skinned character, morph targets, cameras with a light, a grid of materials, a file for each part of the core of glTF and the broken files under `invalid/`. The command `uv run python -m haylen_art.gltf_fixtures --check` fails when a file differs from what the tool writes, and the tooling test `GltfFixturesTest` runs it. |
| `engine/tests/data/images/` | A PNG image made for the tests and the WebP images made from it with the encoder of libwebp, lossless, lossy and lossy with alpha, which the WebP tests decode and compare with it, and for each lossy image a PNG image of the pixels that the pinned libwebp decodes from it, which the tests compare with exactly. |
| `engine/tests/data/video/` | A short H.264 and AAC clip made for the tests, which the Windows tests decode through Media Foundation and [the editor check of the web](#the-editor-check-of-the-web) plays in a browser. |
| `engine/tests/data/web-error-screen/`, `web-wake-lock/`, `web-fullscreen/`, `web-orientation/`, `web-plugins/`, `web-memory/`, `web-screens/`, `web-loading/`, `web-loading-bar/` | The apps of [the checks of the web](#the-error-screen-check-of-the-web), which the web backend builds. |
| `engine/tests/web/` | The pages and the drivers of the checks of the web, of the start check of an app on the web and of the GPU tests of the web, which the Node of the Emscripten SDK runs. Each driver is a class with a static `run` that its last line calls, and they share the session of the debugging protocol of `support/devtools-session.mjs`, the class `DevtoolsSession`, which follows the console and the exceptions of the page and its workers, waits for lines of the log within a bound and records the steps of a check. |
| `engine/tests/consumer/` | The consumer project that `haylen engine consumers` builds, which adds the engine the way another repository does. |
| `engine/tests/native/` | The test library, a C++ library whose C entry points in `NativeTest.cpp` the native interop tests load through `haylen.native` and Varn's `ffi`. They forward to `NativeTestValues` and to `NativeTestLibrary`, which reads and writes the JSON of `HaylenNativeApi` with nlohmann/json. The CMake target `haylen-native-test` builds it as the library `native-test` next to `haylen-tests` and the headless player, where `native.load` finds it by name, copies it next to the desktop player in `bin/haylen`, and names its path in the paths file of the test programs. The Native libraries tests of the test project build the same sources for every platform. |
| `engine/tests/gpu/` | The tests of the null device and of `gpu::DeviceFactory`, which `haylen-tests` runs, and the [GPU tests](#the-gpu-tests) of the real devices, which `haylen-gpu-tests` runs: the conformance suite of the contract, the reference scenes of the 2D renderer, their programs in `shaders/`, the tests of each device in the folder of its API, their helpers in `support/` and the test apps of Apple devices and of Android in `apple/` and `android/`. |
| `engine/tests/data/gpu/` | The reference images of the scenes of the 2D renderer, one PNG per scene, which hold for every graphics API. |
| `engine/tests/data/port/`, `engine/tests/data/port-app/` | The test port, the smallest [port](../platform/ports.md) of the engine, and the app that [the test port](#the-test-port) plays on it. |
| `engine/tests/platform/sdl/` | The tests of the SDL platform layer: the translation of the events of SDL, the controllers, which virtual controllers of SDL stand in for, the requests of fullscreen and the text input of Windows and Linux, which tells a window of the dummy video driver of SDL the line of the caret. They need no window of the system, so `haylen-tests` compiles their sources with them on every desktop. |
| `engine/tests/ui/apple/` | The runner of [the UI tests](#the-ui-tests) of apps on the Apple simulators and devices: its XcodeGen spec `project.yml` and the base class `HaylenUITestCase` in `support/`. |
| `engine/tests/ui/android/` | The runner of [the UI tests](#the-ui-tests) of apps on Android: the Gradle project of a test APK that instruments itself and the base class `HaylenUiTestCase` in `support/`. |
| `engine/tests/ui/windows/` | The runner of [the UI tests](#the-ui-tests) of apps on Windows: the settings of pytest in `pytest.ini` and the base class `HaylenUiTestCase` in `haylen_ui_test_case.py`. |
| `engine/tests/CMakeLists.txt` | The list `HAYLEN_TEST_SOURCES`, which names every test of the core, the object library `haylen-test-support` of the shared helpers and the target `haylen-tests`. |
| `engine/lua/tests/CMakeLists.txt` | The list `HAYLEN_LUA_TEST_SOURCES`, which names every test that runs Lua, and the target `haylen-lua-tests`. |

The target `haylen-tests` links `haylen-test-support`, `haylen::engine`, `haylen::headless`, `haylen::gpu`, the writing side of the content format, SDL for the tests of the SDL platform layer and GoogleTest, whose tests `test::TestProgram` runs once it read the paths file of the program. It includes `engine/tests`, so tests include `support/EngineFixture.hpp`. It also adds `engine/src` to its own include folders, so a test may include internal headers such as `platform/headless/HeadlessHost.hpp`. Apps never see those folders, because the engine libraries keep them private. The target `haylen-lua-tests` links the same helpers with `haylen::lua`, `haylen::player` and the library of the content tool, and adds `engine/lua/tests` and `engine/lua/src` to its include folders, so its tests include `support/LuaFixture.hpp` and the private headers of the Lua layer.

A test program finds the files and folders outside its own folder, such as `engine/tests/data`, the tooling of the checkout, uv, the shader compiler, the native test library and the folders of the players, in the paths file that the build writes next to it with `haylen_write_test_paths` of `engine/tests/cmake/test-paths.cmake`, `haylen-tests-paths.json` next to `haylen-tests`. The function `main` of `test::TestProgram` reads it through `test::TestPaths` before the tests run, and a program without the file stops with a sentence that says to build the tests again. No compile definition carries a path of the tree, since sccache with `SCCACHE_BASEDIRS` hashes a compile without the folder of its tree, so an object that held a path would reach another tree that shares the cache with the path of the first one. The tests `CompileDefinitionPathsTest` of `tools/tests/repository/test_compile_definition_paths.py` fail on a compile definition that takes a path variable, such as `CMAKE_CURRENT_LIST_DIR` or `$<TARGET_FILE:...>`, and name its file and line.

The shader and material tests compile their materials with `haylen app shaders` through `test::MaterialShaders`, which runs the tooling of the checkout with `uv run --frozen --no-sync`. The configure step of the tests syncs the environment of the tooling once with `uv sync --frozen`, so the test programs that CTest runs at once only read that environment and never write into it together. A command that fails throws its exit status with everything it printed, so the failure of a test names its reason.

The function `gtest_discover_tests` registers every test with CTest under its `Suite.Name`. With `NO_PRETTY_TYPES` and `NO_PRETTY_VALUES`, the name of a test never holds the printed value of its parameter, which some compilers print as the raw bytes of an object that change with every build. A value-parameterized suite names its runs with a name generator, such as `Sources/PackageTest.ListsFilesRecursively/zipFile`. A typed suite keeps the numbers that GoogleTest gives its types, such as `SpatialStructureTest.AnswersLikeTestingEveryEntry<0>`, since the versions of CMake before 4.2 cannot read the name of a typed suite that a generator names. So the name of a test stays the same on every compiler and in every build, runs compare by name and a test is found by its name. The tests `TestDiscoveryTest` of `tools/tests/repository/test_test_discovery.py` fail on a value-parameterized suite without a name generator, on a typed suite with one and on a discovery that prints values. Discovery and every test run in the build tree, and the tests find their data through the paths file next to their program, so a test never writes into the sources. Each test has a timeout of 120 seconds, far above the few seconds that the slowest test takes. So a test that hangs fails on its own, and the rest of the suite still runs.

A link of a test program, a benchmark or the player takes gigabytes of memory, and most with the sanitizers. So every link of a Ninja build runs in the pool of links that [links of large programs](build.md#links-of-large-programs) describes, which the memory of the machine sizes, while the sources still compile with every job. A machine of 16 GB, such as a hosted runner of continuous integration, then never runs out of memory in the links. The test `LinkJobsTest.LinksRunInThePoolOfLinks` reads the Ninja files of its tree and fails when the pool lacks the size that the configure gave it or a link of a program or a shared library runs outside it.

On Windows the target also compiles parts of the runtime that need no window: the video decoder of Media Foundation, the font fallback of DirectWrite, the accessibility tree and the reader of the accessibility settings. So `WindowsVideoDecoderTest` decodes the clip of `data/video`, and `WindowsSettingsTest` reads the accessibility settings of the user. On Linux it compiles the font fallback of fontconfig, and on Apple platforms the one of CoreText. The suite builds only on desktop platforms, and only when `HAYLEN_BUILD_TESTS` is on. That is the default when the engine or the root of the repository is the top-level project.

Every test file lives in the namespace of the context it tests, such as `haylen::input`, `haylen::storage` or `haylen::ui`. The shared helpers live in `haylen::test`, one class per file. A test file has no anonymous namespace, no free functions and no namespace-scope variables, which the rule test `tools/tests/repository/test_namespace_scope.py` checks in every source of `engine/`. It holds one fixture class, with the types that only it uses nested in it. Its helpers and constants are members of that fixture, and suites that share one fixture name it through an alias, such as `using AnimatorTest = AnimationTest;`. Every wait of a test has a bound and fails the test when it runs out, a test asserts every optional or pointer that may be empty before it reads through it, and setup that fails fails the test, so a helper that returns a value throws when it cannot. A suite takes the name of its subject with a `Test` suffix, such as `SceneManagerTest` or `Spatial2DLuaTest`. A test takes the name of the behavior it checks, such as `RequiresModulesFromThePackageOnly`.

## The headless host

The class `platform::HeadlessHost`, in `engine/src/platform/headless/`, implements the `platform::Host` interface of the engine without a window or a GPU. So the real engine loop runs in tests.

- The host draws through `gpu::NullDevice` (`engine/src/gpu/NullDevice.hpp`), the GPU device of the headless host. The renderer, textures, render targets and the UI run and record their statistics without drawing anything.
- The device checks every call against the contract of `gpu::Device` and throws `gpu::ContractError` on a broken one, whose rule a test reads with `getRule` through `test::ContractRule::of`. So a test fails when the engine uses an object that does not exist, opens a pass inside another, draws outside a pass or without a pipeline, leaves a slot of the program unbound or hands a uniform block the wrong size. It also fails when the engine writes the dynamic images of a frame in more than one call or after its first pass, since a real device stages every image of a frame before it copies any of them, and when a pass samples a mip level and a layer that it draws or resolves into, while a view of the other levels and layers is allowed.
- It checks the rest of the contract the same way. An image fits its type, layers, mip levels, sample count and format, and a texture brings the pixels of every layer of every level. The attachments of a pass share one size and sample count, a multisampled color resolves into a render target of one sample of its format, a multisampled depth without stencil resolves by a mode that the capabilities hold, a transient image keeps nothing past its pass and is never sampled, viewed or read back, and a pipeline draws only in a pass whose attachments match its targets. A draw comes after the bindings and every uniform block of its pipeline, samples no attachment of its own pass and no image that the pass resolves into, and reads only the indices its buffer holds. A texture slot that filters takes only an image of a format that the device filters, and a sampler slot that does not filter takes no sampler with a linear filter, as WebGPU requires. A buffer has usages that the device has and that serve together, a frame writes each part of a stream buffer once, before a pass binds it, writes into dynamic buffers, copies and readbacks reach whole words inside buffers whose usages allow them, and a uniform block reads a uniform buffer at an aligned offset or the uniforms of its slot, never both. Debug groups close in the pass that opened them, the swapchain passes of a frame into one surface follow one another, and the surface goes and comes back in turn between frames.
- Its capabilities say what the engine may use. By default it samples every format, renders every uncompressed format, blends into and filters all but the 32-bit floats, writes the color formats but `Rgba8Srgb` and `Bgra8` as storage images resolves multisampled render targets and depths by every mode and keeps transient images in no memory, but blends every color of a pipeline alike, as OpenGL ES does. A test that makes it with other `gpu::Device::Capabilities` sees how the engine behaves on a device that lacks a feature.
- Its pools limit how many images, buffers, samplers, programs and pipelines exist, like the pools of a real device.
- It keeps what the last committed frame did, which a test reads with `fixture.host().getGpu().getLastFrame()`. That is its passes, with whether each drew into the swapchain, its clear color, the write masks of its pipelines and its draws, and the image writes, their bytes, the buffer writes and the mip generations of the frame. The method `getLastWrites()` returns the regions of the last call of `writeImages` with the images, layers and pixels they wrote, so a test sees exactly what an upload sent. The device keeps them only after `setRecordingWrites(true)`, since the copy of the pixels would count among the allocations of the engine that other tests measure.
- It counts the waits for the display between frames, which `getDisplayWaits` gives, and `getPresentedWaits` how many of them followed frames that presented, so a test sees that the player waits for the display after every frame. A wait inside a pass throws. The method `setInputAge(seconds)` sets the age of the input that it reports, since the headless host shows no frame.
- The method `lose()` of `gpu::NullDevice` loses the device, as a reset of the GPU does, so `isLost` answers `true` and a test follows what the platform does with a lost device.
- A `gpu::NullDevice` that a test makes with a shader language, such as `gpu::Device::Language::Glsl300es`, asks every program for code in that language. So a test sees what a shader package lacks.
- The root module `haylen` reports `'none'` as its `graphicsApi` and `'headless'` as its `platform`.

Audio:

- The audio mixer of the headless host has no device and keeps time. It mixes the time of each frame into silence, so voices, fades and music end as they would on a device. A mixer that a test makes without a device mixes only when the test asks it to.
- Tests of a mixer with a device give it a `port::AudioOutput` of their own. Such an output refuses the audio, opens a playback that never reads the mix or reads it on a thread of its own, or keeps the opening waiting the way an audio service that hangs does. So no test reaches the audio hardware.
- The method `setAudioOutput(backend)` gives the mixers of the engines created afterwards a device that opens through such a backend. The option `audioOutput` of the engine fixture sets it.

What the host records and changes:

- User data goes to a folder that the test chooses, and `getPersistCount()` counts the requests to make it durable.
- Bridge calls go to `getPlatformCalls()` with their JSON parameters and byte buffers, instead of reaching native code. The calls that the bridge gave up through a timeout or a cancel go to `getCancelledCalls()`.
- The methods `resize(size)`, `setSafeAreaInsets(insets)`, `setFold(fold)` and `setGamepad(index, state)` change what the engine sees. The methods `getTitle()`, `getCursor()`, `getMouseMode()`, `isKeyboardVisible()` and `isQuitRequested()` report what the engine asked for.
- The method `getNativeViews()` returns the `platform::NativeViews` of the headless screen. A test calls its `reserveInsets(key, insets)`, `releaseInsets(key)`, `coverApp()` and `uncoverApp()` from any thread, the way the native views of plugins do. The engine takes them at the start of the next frame, and they outlive the engines that a test restarts on the host.
- The method `setNativePlugins(ids)` sets the plugins whose native part the headless platform reports. The method `getErrorReports()` returns the JSON report of every error that stopped an app, in order.
- The method `setSystemInfo(info)` sets what the headless system reports to the apps that start afterwards. It starts as a desktop of the operating system that runs the tests, with the cores of the machine, and the null device names no GPU. The methods `setTheme(theme)` and `setBattery(battery)` change the theme and the battery from any thread, the way platform services report them. The engine publishes the change at its next frame.
- Fullscreen, the modes of the mouse and keeping the screen on answer at once with the answer of `setWindowAnswer(answer)`, `Granted` until a test changes it, and `holdMouseModeAnswer()` keeps the answer of the next mode of the mouse until `answerHeldMouseMode(answer)` gives it, the way a browser answers a lock of the pointer only once the person clicks.
- The writes and reads of the clipboard answer at once with the answer of `setClipboardAnswer(answer)`, `Granted` until a test changes it. The method `getRumbles()` returns every rumble of a gamepad that the engine asked for.
- The method `setPermission(answer)` sets the answer of every check of a permission, and `setPermissionAnswer(answer)` the one of every request, whose kinds `getPermissionRequests()` returns in order. The method `setPermissionAnswersHeld(true)` holds the answers of the requests until `answerPermissions()`, the way a person takes a while to answer the prompt of the system.
- The method `enableDevelopment(folder)` gives the host a `platform::DevelopmentSession`, so the engines created afterwards run in development. With a folder, the session scans it for changes the way the player does. It outlives the engines that a test restarts on the host, like the session of the runtime.
- The method `setNetworkRequirement(sentence)` sets the sentence that the network errors of the apps that start afterwards end with, the way Android reports an app without the permission `INTERNET`.
- The method `getScreenRequests()` returns the `ScreenRequest` of every screen of a plugin that the engine handed to the platform, once it covered the app. The method `getCancelledScreens()` returns the ids of the screens it gave up. A test ends a screen from any thread through `ScreenRelay::finish(id, ok, resultJson, buffers)`. It restores the end of a screen of an earlier process through `ScreenRelay::restore`, the way platform code does. The screen that shows belongs to the process, like the covers of native libraries, so a test ends the screens it opened.

Only one engine runs at a time in a process. Creating a second one throws `Only one engine can run at a time. Destroy the engine that runs before creating another.`. So a test never creates two fixtures at once. CTest runs every test in a process of its own, so tests still run in parallel.

## The engine fixture

The class `haylen::test::EngineFixture` is a running engine on the headless host, with a package in memory.

```cpp
explicit EngineFixture(std::map<std::string, std::string> files = {}, std::unique_ptr<core::Application> application = nullptr);
EngineFixture(std::map<std::string, std::string> files, std::unique_ptr<core::Application> application, Options options);
```

The argument `files` maps package paths to their contents. Unless the map has it, the fixture adds a `haylen.json` with the name `Test App` and the identifier `com.haylen.tests`. It reads the configuration, creates the engine with the given application, or with a `test::TestApplication` that runs no code, so the tests of the core drive the engine from C++, and starts it. User data goes to a temporary folder, which the fixture removes afterwards.

The struct `EngineFixture::Options` has four options:

- `development` turns on development on the host before the engine starts, as the player does with `--dev`. A test changes paths with `fixture.package().setFile`, queues them with `fixture.host().getDevelopmentSession()->addChanges(paths)`, and the next frame applies them.
- `developmentServer` names the WebSocket address of a development server that the session connects to. The package then plays under an `io::OverlayPackage` that takes the files the server sends, as the runtime of the web plays it.
- `audioOutput` gives the mixer a device that opens through a `port::AudioOutput` of the test.
- `gpuDevice` makes the GPU device that draws the engine instead of the null device, which [the GPU tests](#the-gpu-tests) use for the reference scenes.

| Member | Purpose |
| --- | --- |
| `engine()`, `host()`, `package()` | The `core::Engine`, the `platform::HeadlessHost` and the `io::MemoryPackage`, to drive the engine and check its state. |
| `restart()` | Replaces the engine with a new one that runs the package with the application of the fixture on the same host, as the runtime restarts an app. What the host keeps, such as the covers of the app, outlives it. |
| `frames(count, seconds)` | Runs `count` frames of `seconds` each, one sixtieth of a second by default. |
| `frameUntil(condition, timeout)` | Runs frames until `condition` returns `true` or the timeout passes, ten seconds by default. It sleeps one millisecond between frames, so worker threads can finish. It returns whether the condition was met. |

The class `haylen::test::LuaFixture` of `engine/lua/tests/support/` is the engine fixture of the tests that run Lua. It adds an empty `source/main.lua` unless the map has one, runs a `lua::Application` unless the test gives another application, at the start and at every restart, and adds these members:

| Member | Purpose |
| --- | --- |
| `lua()` | The `lua_State*` of the app. |
| `lua(source)` | Runs a chunk named `test` and returns its first result converted with `tostring`, or `error: ` followed by the message when it fails. |
| `runLua(source)` | Runs a chunk and throws `std::runtime_error` when it fails, for setup code. |
| `developmentSession()` | The `platform::DevelopmentSession` of the host, which throws for a fixture that runs outside development. |

The folder `support/` holds the other shared helpers.

| Helper | Purpose |
| --- | --- |
| `TestApplication(onStart)` | An application whose `start` runs the given function, for tests that add plugins or push C++ scenes, in `support/TestApplication.hpp`. |
| `DrawingScene(draw)` | A scene whose `render` runs the given function inside a real frame, in `support/DrawingScene.hpp`. |
| `FrameRenderer::renderOnce(fixture, draw)` | Runs one frame of a `DrawingScene` and returns the statistics of the 2D renderer, in `support/FrameRenderer.hpp`. |
| `UiFixture` | A running engine with GUIs mounted from JSON, which gives them the pointer, touches, clicks, drags, the wheel, keys and gamepad buttons of a player and reports their events, reads the metrics of the theme and the clips of the last frame and writes lists of labels, in `support/UiFixture.hpp`. Its `getComponent(gui, id)`, `getDrawData(ui)` and `getGuiDrawList(ui)` throw when the component or the frame is missing. |
| `ComponentFixture` | A running engine whose component tests mount GUIs, give them input and read the events of the components without the focus events that clicks also cause, in `support/ComponentFixture.hpp`. |
| `RecordingScreen` | A screen of the navigation that builds its GUI from a JSON tree and writes every hook it receives to a shared log as `name:hook`, in `support/RecordingScreen.hpp`. |
| `RecordingScene(name, log, transparent, processMode)` | A scene that writes every hook it receives to a shared log as `name:hook` and counts its updates and renders, in `support/RecordingScene.hpp`. It loads at once, through a deferral that the test completes, or with a failure, and preloads the asset groups it lists. Its function `onHook` runs with the entry of every hook right after the log gets it, so a test can clear the stack or fail the hook in the middle of a change. Its `completeLoad()` and `failLoad(error)` throw when no load waits. |
| `RecordingEffect(switchAt, exitAt)` | A transition effect with the given switch and exit points, which records the progress and the images it draws, in `support/RecordingEffect.hpp`. |
| `TemporaryDirectory` | A unique folder under the temporary folder of the system, removed afterwards, with `getPath()` and `write(relative, content)`, in `support/TemporaryDirectory.hpp`. A folder that cannot go, such as one whose file a test still holds open on Windows, fails the test with its path and the reason, so a test closes every file of its folder before the folder goes. A native library stays loaded for the rest of its process, so a test loads none from such a folder. |
| `GltfFiles::triangle()`, `GltfFiles::glb(document, binary)`, `GltfFiles::append(binary, values)`, `GltfFiles::getFolder()` | A valid triangle with positions, normals and indices that the tests of a rule of glTF change in one place, the GLB file of any JSON and binary chunk, the bytes that a test adds to a binary chunk, and the package of the glTF test files, in `support/GltfFiles.hpp`. |
| `TestFiles::read(file)`, `TestFiles::readText(file)`, `TestFiles::write(file, data)`, `TestFiles::append(file, text)`, `TestFiles::damage(file, offset)` | Reads, writes, appends to and damages the files of a test on disk, and throws when the system refuses, so a test never goes on with bytes it did not get. The damage flips the lowest bit of one byte, so the file keeps its size. In `support/TestFiles.hpp`. |
| `TestFiles::bytes(text)`, `TestFiles::toText(data)`, `TestFiles::pngImage(width, height, rgba)`, `TestFiles::wav(sampleRate, channels, samples)`, `TestFiles::randomBytes(size, seed)` | Test data: raw bytes, the bytes of a file as the text of a package in memory, a PNG image of one color, a 16-bit WAV file of the given samples, and bytes that look random but are the same for the same seed, in `support/TestFiles.hpp`. |
| `AudioFiles::read(name)`, `ZipArchives::write(file, entries)` | The sound files of the test data, and zip archives that libzip writes for the package tests, which throw when the file is missing or libzip refuses an entry, in `support/AudioFiles.hpp` and `support/ZipArchives.hpp`. |
| `ActionBindings::parse(text)`, `MaterialShaders`, `TiledHelper`, `Physics2DHelper::requireHit(hit)`, `VectorExpectations::expectNear(actual, expected)` | The bindings of action maps, the materials that the shader tests compile with `haylen app shaders`, the layers, tilesets, tiles and properties of Tiled maps, the hits of physics queries and near vectors, which throw or fail the test when what a test expects is missing, in `support/`. |
| `ContentAppFixture`, `ReleaseFiles::read(folder)`, `CatalogFiles::find(catalog, path)`, `DisplayLayout` | An app that runs a protected release with a content server, the files that a release or a publication lays out, the files of a catalog that a test expects, and the two displays of a desktop that the window tests place windows on, in `support/`. |
| `FontCollection`, `DamagedFonts` | Fonts that the tests make from the fonts of the test data: collections of several faces, as systems ship them, and fonts damaged the way a hostile file is, in `support/FontCollection.hpp` and `support/DamagedFonts.hpp`. |
| `DamagedNavMeshes::damage(input)`, `DamagedNavMeshes::read(bytes)` | The `.navmesh` file of a small room, with obstacles or without, which an input damages the way the fuzzer of navigation meshes does, and the queries that the fuzzer asks of what reads, so a test replays an input that the fuzzer found, in `support/DamagedNavMeshes.hpp`. |
| `FakeVideoDecoder` | A video decoder that makes solid frames, whose red channel counts them, and a constant sound, the way the decoder of a platform decodes a file, and logs what the video asked of it, in `support/FakeVideoDecoder.hpp`. |
| `ReleaseFixture` | Builds the protected release of an app package with fixed test keys through `content::ReleaseBuilder`. Each build goes into a temporary folder of its own, which `getFolder()` names, and reuses the release of the build before. It opens the release as one package with `open()`. In `support/ReleaseFixture.hpp`. |
| `DebugClient(host)` | A client of the Debug Adapter Protocol with a debugger of its own on a development session of its own, which `connect(L)` attaches to the Lua state of a fixture. It records every message of the debugger and, while the debugger halts the app, takes the steps that `then` queued, each once the requests of the step before were answered, so a test drives halts, steps and evaluations the way an editor does. In `support/DebugClient.hpp`. |
| `CountingPackage(inner)` | Passes a package through and counts the bytes that its readers read and the largest single read, so a test shows which parts of a file an operation touches. With `watch(thread)` it counts the reads of one thread, so a test shows that the thread that mixes audio never reads. In `support/CountingPackage.hpp`. |
| `ContentServer`, `LimitedStoreFiles`, `QuotaStoreFiles`, `BrowserStoreFiles`, `GatedStoreFiles`, `GatedManifestStoreFiles`, `CrashingStoreFiles`, `ServiceKeyProvider`, `StorePackSource`, `PrivateFiles` | The places where the content system meets the world, in `support/`: a local server that serves ranges and misbehaves on purpose, store files on a device with little room, store files in a browser that runs out of quota, store files that read only what a run wrote or loaded, as the store of the web does, store files whose appends or reads of manifests wait while a test holds them, as a slow device does, store files that lose power during a chosen write, which reaches the disk only in part, a key provider that hands out keys on request from a thread of its own, a source of packs like the plugin of a store, and the check that a file opens for its owner alone. |
| `AllocationTracker` | Counts the allocations of the current thread while it lives, with the largest one and the total, through the global allocation functions that the test program replaces. The program replaces the plain, array and nothrow forms alike, as every benchmark that counts its allocations does, since a sanitizer that replaces the forms a program leaves out would free its own allocations with the `free` of the program, and the tests `AllocationReplacementsTest` of `tools/tests/repository/test_allocation_replacements.py` check it. So a test shows that an operation never allocates a whole file or package. With the checked iterators of the debug library of MSVC, which allocate a proxy for every container, it leaves out the allocations of the size of that proxy. On Apple platforms it also leaves out what the GPU driver of the system, the Metal driver of the simulators and the validation layer of Metal allocate for every command buffer, which no device of the engine can avoid, so the GPU tests check the allocations of the engine alone. On Linux and Android it leaves out what the Vulkan loader, its validation layers, the drivers, the compiler of software drivers and the libraries of EGL and OpenGL ES allocate, which reach the allocation functions of the test program too, from the first caller outside the program and the C++ library. On the web it leaves out the handles that the port of WebGPU makes in the memory of the program for every command encoder, pass and command buffer, which it finds through the functions of the port on the stack of the allocation. In `support/AllocationTracker.hpp`. |
| `EventLoop::yield()` | Gives the event loop of the platform a turn while a test waits, such as for a copy of a render target. In the browser that turn settles the promises of WebGPU, and on other platforms it is a short pause. In `support/EventLoop.hpp`. |
| `Environment::get(name)` | Reads a variable of the environment that the GPU tests take, such as `HAYLEN_TEST_GRAPHICS_API`, and gives an empty string when it is not set. It reads through `_dupenv_s` with MSVC, whose C library deprecates `std::getenv`, so the build stays free of warnings there. In `support/Environment.hpp`. |
| `ContentParsers::parse(input)` | Feeds bytes to the parser of the content formats that the first byte picks, and lets only content errors through, for the hostile input tests and the fuzzer, in `support/ContentParsers.hpp`. |
| `SchedulerPump::pumpUntil(scheduler, condition, timeout)` | Advances the event loop of a scheduler of Varn the way the engine does once per frame until the condition holds, such as the scheduler that a `core::JobSystem` without an engine owns, which the `JobSystem` tests use. In `support/SchedulerPump.hpp`. |

The fixture of a test file builds the data that only that file needs, such as the bands of the image palette tests. Files that code cannot build live in `engine/tests/data/`, such as the fonts and the tones of the audio tests.

## Testing Lua bindings

A binding test runs Lua through the fixture and checks what matters to an app: returned values, engine state, error messages and results that arrive later.

- Compare returned values as strings. The call `fixture.lua("return hash.size")` returns `"3"`, and a float returns `"32.0"`.
- Check validation with the message that an app would see, as in `EXPECT_NE(fixture.lua("spatial2d.newHashGrid(-2)").find("positive cell size"), std::string::npos)`.
- Check callbacks that fail through `fixture.engine().getError()`, the `core::AppError` that the error screen shows, with its message, position and frames.
- Advance frames for anything asynchronous. Promises settle and coroutines resume during a frame, so a test waits with `frameUntil`.
- Check engine state through `fixture.engine()` and `fixture.host()` when a binding changes the engine, such as the window title or a platform call.

The test `Spatial2DLuaTest.StoresLuaValuesInEveryStructure` in `engine/lua/tests/2d/spatial/Spatial2DTests.cpp` is a compact model for a synchronous module. A test like this one covers `jobs.spawn`, whose promise resolves in a later frame, as the tests of `JobsLuaTest` in `engine/lua/tests/core/CoreLuaTests.cpp` do:

```cpp
#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::core {

TEST(JobsLuaTest, ResolvesSpawnedJobsInLaterFrames) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local async = require('async')
        local jobs = require('haylen.jobs')
        local limit = 100
        async.spawn(function()
            total = jobs.spawn(function()
                local sum = 0
                for i = 1, limit do
                    sum = sum + i
                    jobs.checkpoint()
                end
                return sum
            end):await()
        end)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return total"), "nil");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return total") != "nil"; }));
    EXPECT_EQ(fixture.lua("return total"), "5050");
    EXPECT_NE(fixture.lua("require('haylen.jobs').spawn(42)").find("function expected"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::core
```

To add a test for a new binding:

1. Add the test to the file of its module, or create `engine/tests/<module>/<Module>Tests.cpp` and add it to `HAYLEN_TEST_SOURCES` in `engine/tests/CMakeLists.txt`.
2. Cover the results, the argument errors, the failures of callbacks and every asynchronous path. Write tests for behavior that an app relies on, not tests that restate the implementation.
3. Wrap multi-line raw strings, such as Lua and JSON sources, and multi-line lambdas in `// clang-format off` and `// clang-format on`, as the example does.
4. Run the tests, the coverage report and the formatter, as the next sections describe, and document the binding in its page `docs/lua-api/<module>.md`.

## Running the tests

```sh
haylen test
haylen test --config Release --jobs 4
haylen test --sanitizers address --shard 2/4
```

The command `test` builds every target of the tree, `haylen-tests`, `haylen-lua-tests`, the player `haylen` for this machine and the starter C++ app among them, and runs CTest, which runs the tests of both programs, with `--output-on-failure` in parallel. The player links the runtime of this machine, the platform layer of SDL in `engine/src/platform/sdl/` and the folder of the platform, such as `engine/src/platform/apple/`, which no test program compiles, so a change that breaks the runtime fails the tests although no window opens. In a tree that holds the test programs, the player adds 79 compile and link steps, which took 23 seconds with four jobs on a Mac with Apple silicon, and nothing once they are up to date. The starter C++ app is the program `haylen-cpp-template`, which the tests build with the headless player and the settings of the engine from `templates/cpp/src/App.cpp` of [`haylen new`](../reference/commands.md#new), whose path the root project hands the engine in [`HAYLEN_CPP_TEMPLATE`](build.md#cmake-options), so a change of the public API that breaks the template fails the `tests` job of every push. It configures `build/engine/<host>-<config>` when needed, as the [build trees](build.md#build-trees) describe. The option `--config` picks the configuration, `Debug` by default, `--sanitizers` builds a tree with [sanitizers](#sanitizers), `--cmake-target` names a CMake target, which repeats, that the build makes before CTest runs, every target of the tree by default, and `--jobs` sets the jobs of the build and of CTest. The option `--target` names where the tests run, this machine by default, with the names that the app commands and `haylen devices` use. With `--shard`, such as `--shard 2/4`, it runs one of the equal parts of the suite, so several machines run it side by side, and with `--target web` it runs one part of the checks of the web, which take their places in the order this guide lists them. CTest numbers the tests that the build discovered in one fixed order and runs each test in a process of its own, so the shard `2/4` runs the tests 2, 6, 10 and on through `--tests-information 2,,4`, and the shards together run every test once. The variables `GTEST_SHARD_INDEX` and `GTEST_TOTAL_SHARDS` of GoogleTest split the tests of one process, so they do not apply to a suite where every process runs one test. With `--target web` it runs [the error screen check of the web](#the-error-screen-check-of-the-web), [the wake lock check of the web](#the-wake-lock-check-of-the-web), [the fullscreen check of the web](#the-fullscreen-check-of-the-web), [the orientation check of the web](#the-orientation-check-of-the-web), [the plugin check of the web](#the-plugin-check-of-the-web), [the editor check of the web](#the-editor-check-of-the-web), [the memory check of the web](#the-memory-check-of-the-web), [the screens check of the web](#the-screens-check-of-the-web), [the canvas check of the web](#the-canvas-check-of-the-web), [the text input check of the web](#the-text-input-check-of-the-web), [the gamepads check of the web](#the-gamepads-check-of-the-web) and [the loading check of the web](#the-loading-check-of-the-web) instead, and with `--gpu` on the web, on Android, on the Apple simulators, on Mac Catalyst or on an iOS, tvOS or visionOS device it runs [the GPU tests](#the-gpu-tests) there. With `--app` it runs [the start check of an app on the web](#the-start-check-of-an-app-on-the-web) with `--target web`, [the start check of an app on Android](#the-start-check-of-an-app-on-android) with `--target android`, or [the quit check of an app on a Mac](#the-quit-check-of-an-app-on-a-mac) with `--target macos` or `--target catalyst`, instead. With `--libraries` and `--target android` it runs [the tests of the Android libraries](#the-tests-of-the-android-libraries). With `--port` it builds and plays [the test port](#the-test-port), and with `--ui` it runs [the UI tests](#the-ui-tests) of an app on a simulator. The checks of the web, the start check and the UI tests build their apps through the backends, which first build the SDK of their target when no installed SDK of the current engine sources holds it. The checks of the web and a Release start check also need the desktop SDK of this machine, whose content tool builds their protected releases, as [engine SDKs](build.md#engine-sdks) describe.

Run one suite or one test through CTest or through the executable:

```sh
ctest --test-dir build/engine/macos-debug -R Spatial2DLuaTest --output-on-failure
build/engine/macos-debug/bin/haylen-lua-tests --gtest_filter='Spatial2DLuaTest.*'
```

## The GPU tests

The executable `haylen-gpu-tests` runs on the real GPU devices of the build, while `haylen-tests` runs on the null device. It links `haylen::gpu`, and the tests take each graphics API that the build compiled as a parameter, so each test runs once per device and takes the name of its API, such as `GpuBlendTest.BlendsWithEveryFactor/vulkan`.

```sh
haylen test --gpu
haylen test --graphics-api vulkan
HAYLEN_TEST_GRAPHICS_API=metal build/engine/macos-debug/bin/haylen-gpu-tests --gtest_filter='GpuTextureTest.*'
HAYLEN_TEST_GPU_SOFTWARE=1 build/engine/windows-debug/bin/haylen-gpu-tests.exe
```

The option `--gpu` of `haylen test` builds the executable and runs it on every device of the build, and `--graphics-api` with a name of `gpu::Device::kApiNames` runs it on that device alone, through the environment variable `HAYLEN_TEST_GRAPHICS_API`. CTest does not run these tests, so `haylen test` without them runs only `haylen-tests`.

- The fixture `test::GpuFixture` creates the device of its API offscreen with the validation of the API on, through `GpuFixture::makeDevice`, which waits until `gpu::DeviceFactory::prepare` says the API is ready and then calls `gpu::DeviceFactory::create`. The environment variable `HAYLEN_TEST_GPU_SOFTWARE=1` asks the devices for the software rasterizer of their API, such as WARP on Direct3D or the fallback adapter of the browser on WebGPU, so a machine with a GPU runs the tests as a machine of continuous integration without one does. The variable `HAYLEN_TEST_GPU_LOW_POWER=1` asks them for the GPU that uses the least power, such as the integrated GPU of a laptop that has two. A device whose API has no such choice ignores them. The OpenGL APIs draw into the context of a hidden drawable that `test::OffscreenSurface` makes, which the OpenGL device brings to the tests and the benchmarks through `HAYLEN_GPU_OFFSCREEN_SOURCES`, an EGL pixel buffer on Linux and Android, a hidden WGL window on Windows and the canvas of the page on the web. Like the contexts of apps, these contexts ask to be lost when the GPU resets, so a reset fails the test as a lost device instead of leaving it waiting for a frame that the GPU never finishes. The OpenGL device adds its own tests of its state cache, shader programs, upload ring and frames, which run on OpenGL and OpenGL ES wherever the machine makes their contexts. A device that cannot start on the machine skips the test with the reason, such as a machine without Vulkan. When `HAYLEN_TEST_GRAPHICS_API` or `--graphics-api` names the API, a device that cannot start fails the test instead, so a run of continuous integration never passes without the device it counts on.
- Every error that reaches the log while a test runs fails it, through `test::LoggedErrors`. The devices log the messages of the validation of their API as errors, so a call that the API rejects fails the test.
- The conformance suite draws into render targets and reads them back with `GpuFixture::read`, which commits frames until the copy finishes and hands the rows with the top row first. It covers clears, viewports and scissors, kept passes, four color targets, the resolve of multisampled targets, transient attachments that live within their pass, depth resolves by every mode of the device, alpha to coverage, mip levels and layers of render targets, triangles, strips, lines, indexed and instanced draws, uniforms per draw, stream buffers, writes into dynamic buffers and copies between buffers in their order among the passes, buffer readbacks, uniform blocks read from uniform buffers, every blend factor and operation, write masks, independent blending, depth, stencil, comparison samplers, every pixel format the device marks, the linear filtering of every format it marks filterable, arrays, volumes, cubes, cube arrays, views of mip levels and layers, writes into every mip level and layer of dynamic images, generated mip levels checked against a box filter of the level above, depth drawn into one layer of an array, resolves into a mip level and a layer, a pass that samples the level above the one it draws into, mip levels, filters, wraps, levels of detail, dynamic images, objects destroyed while their frames run, frames that allocate nothing, GPU timing and programs prepared ahead. It also makes every program and variant of the shader packages of the renderer on each device, so the code the shader compiler writes for its language compiles and fits the bindings of the device.
- The reference scenes run a real engine through `test::EngineFixture` with the option `gpuDevice`, which draws the engine through the device instead of the null device. Each scene draws shapes, sprites, text, lights and shadows, particles, post-processing, render targets or groups whose blends mix with what lies below into a render target, reads it back and compares it with its PNG in `engine/tests/data/gpu` through `test::ImageComparison`, within a small tolerance for the edges that APIs rasterize apart.

The references come from the first device that draws the scenes right, and every other device matches them. To write them, run the GPU tests with `HAYLEN_GPU_REFERENCES=write`, which writes the image of each scene to its reference and names it in the output, then look at every image before you commit it. A run without the variable never writes a reference. A missing reference fails its test, and a scene that differs keeps the image it drew and the difference in `gpu-test-output` of the build tree.

```sh
HAYLEN_GPU_REFERENCES=write HAYLEN_TEST_GRAPHICS_API=metal build/engine/macos-debug/bin/haylen-gpu-tests --gtest_filter='GpuRenderer2DTest.*'
```

On the web, `haylen test --gpu --target web` builds the GPU tests in `build/engine/web-gpu-tests-debug` and runs them in the page `engine/tests/web/gpu-tests.html` of a headless Chrome, whose WebGPU draws through SwiftShader on a machine without a GPU for it. Every headless Chrome of the tooling starts with `--enable-unsafe-webgpu`, which offers WebGPU without the list of blocked adapters, and `--enable-unsafe-swiftshader`, which lets WebGPU and WebGL2 fall back to SwiftShader. On macOS and Windows it adds `--use-angle=swiftshader`. On Linux it adds `--use-angle=vulkan` and `--enable-features=Vulkan`, which Chrome's guide to WebGPU in headless Chrome gives, with `--use-vulkan=swiftshader`, which makes the SwiftShader that ships with Chrome the Vulkan driver of its compositor and of WebGPU. The Vulkan back end of ANGLE loads the Vulkan drivers of the system instead, so the tooling also starts the browser with the variable `VK_DRIVER_FILES` of the Vulkan loader set to `vk_swiftshader_icd.json`, the manifest of that SwiftShader next to the executable of Chrome, and ANGLE, the compositor and WebGPU all run on the Vulkan of SwiftShader on any machine. On a machine without a Vulkan driver of its own, such as a runner of continuous integration, the GPU process of Chrome would otherwise fail to start, and the GPU process that Chrome starts in its place takes the device of every page that presents a WebGPU canvas away. A Chrome without that manifest next to its executable stops the check with a message that says so. Chrome on Linux presents a WebGPU canvas only while it composites through Vulkan, and with ANGLE on the OpenGL of SwiftShader it takes the device of a page away as soon as the page configures a WebGPU canvas, as the [WebGPU guide](../graphics/webgpu.md#lost-devices) describes. That guide also gives `--disable-vulkan-surface`, which the tooling leaves out, since headless Chrome on the Vulkan of SwiftShader then shows a WebGPU canvas only in the first frame of the page and leaves it black in every later screenshot, while it shows WebGL2 canvases. The class `HeadlessBrowser` of `tools/haylen/engine/headless_browser.py` holds these flags and the driver. The browser hands over the adapter of WebGPU and the copies of render targets only in a turn of its event loop. So the tests wait through `test::EventLoop::yield`, which gives the browser that turn through the promise integration of WebAssembly. The page preloads the reference images into the folder `/gpu` of its files and reads the images of the scenes that differ from `/gpu-test-output` while its runtime exits, before its files close, so nothing reaches the runtime once it ended. The driver `engine/tests/web/gpu-tests.mjs` prints what the tests print, writes those images into `gpu-test-output` of the tree and reports the status of the tests with every stop and uncaught exception of the page. The run fails when the tests fail or do not finish in time, and when the page stops or throws at any moment, even after the tests finished.

```sh
haylen test --gpu --target web
haylen test --gpu --graphics-api webGpu --target web
haylen test --gpu --graphics-api webGl2 --target web
```

On Android, `haylen test --gpu --target android` builds the GPU tests for the ABI of the device in `build/engine/android-gpu-tests-<abi>-debug` as the library of a test app, since a program that adb starts reaches the Vulkan driver of some devices only from an app. The command packages the library and the reference images into the APK of `com.haylen.gputests`, a NativeActivity without Java code. The tool `aapt2` links it against the newest platform of the Android SDK, and `apksigner` signs it with a key that the tree keeps. The command installs the app on the device that `--device` names or on the only one connected. Without any, it starts an emulator of the first virtual device of the Android SDK without a window and shuts it down when the tests end. With `HAYLEN_TEST_GPU_SOFTWARE=1` that emulator draws through SwiftShader, as a machine without a GPU for it needs. The command starts the app with the variables that start with `HAYLEN_` or `GTEST_`, which the app takes from the string array extra `environment` of its intent. It hands those of GoogleTest to it as the arguments they stand for, since GoogleTest reads its variables when the library loads, before the activity starts. The command prints what the tests print, which the app writes to the log of the device under the tag `haylen-gpu-tests`. The app copies the reference images from its assets into its files, runs the tests on a thread of their own, finishes its activity and quits with their status. It finishes the activity first because Android starts the activity of a process that quits while it shows again, with the intent it had. The command starts the app with `am start -S`, which stops a run that still goes on. It writes their results to `results.xml` and keeps the scenes that differ next to it in `gpu-test-output` of its files. The app is debuggable, so the command copies that folder into `gpu-test-output` of the tree through `run-as`. Then it uninstalls the app and fails when a test failed or the app quit before it wrote its results.

```sh
haylen test --gpu --target android
haylen test --graphics-api openGlEs --target android --device emulator-5554
```

On the Apple simulators, `haylen test --gpu --target ios-simulator`, `--target tvos-simulator` and `--target visionos-simulator` build the GPU tests for the simulator in `build/engine/<platform>-gpu-tests-debug`, as a plain executable for the architecture of the Mac. They start it inside the simulator with `xcrun simctl spawn`, which hands the tests the variables that start with `HAYLEN_` or `GTEST_` through the prefix `SIMCTL_CHILD_`. A simulator shares the files of the Mac, so the tests read the reference images and keep the scenes that differ in `gpu-test-output` of the tree through the paths file next to them, as on the Mac. The option `--device` takes the name or the id of a simulator. Without it the tests take a booted simulator, or else the first iPhone, Apple TV or Apple Vision Pro. A machine without the simulator runtime of the platform stops with the command that installs it, such as `xcodebuild -downloadPlatform visionOS`. A simulator that was shut down boots without a window and shuts down when the tests end. With `--target catalyst` the tests build for Mac Catalyst in `build/engine/catalyst-gpu-tests-debug` and run on the Mac itself.

```sh
haylen test --gpu --target ios-simulator
haylen test --gpu --target ios-simulator --device "iPad Pro 11-inch (M5)"
haylen test --gpu --target tvos-simulator
haylen test --gpu --target catalyst
```

On iOS, tvOS and visionOS devices, `haylen test --gpu --target ios`, `--target tvos` and `--target visionos` with `--device` and the name or the id of a device, which `xcrun devicectl list devices` lists, build the GPU tests in `build/engine/<platform>-gpu-tests-debug` as an app, since a device starts no plain executable. The Xcode generator builds the app `com.haylen.gputests` and signs it for the development team that `HAYLEN_APPLE_TEAM` names. The app carries the reference images in its bundle, shows an empty window and runs the tests once its scene is active, because Metal takes no work from an app in the background. The command installs it with `xcrun devicectl`, launches it with the variables that start with `HAYLEN_` or `GTEST_` through the prefix `DEVICECTL_CHILD_` and prints what the tests print. The app writes its results to `results.xml` and keeps the scenes that differ next to it in `Library/Caches/gpu-test-output` of its container, the one folder that tvOS lets an app write. The class `test::GpuTestFiles` finds both folders, in the bundle and the container there and in the source and build trees elsewhere. When the app quits, the command copies that folder into `gpu-test-output` of the tree, uninstalls the app and fails when a test failed or the app quit before it wrote its results. An iPhone or iPad must be unlocked to launch the app. An Apple TV must be awake and show no screen saver, because tvOS refuses to launch an app while it sleeps and keeps an app that launches behind the screen saver in the background, where the tests wait. The app keeps the idle timer off, so no screen saver starts while the tests run.

```sh
haylen test --gpu --target ios --device "iPhone"
haylen test --gpu --target tvos --device "Living Room"
```

## The test port

```sh
haylen test --port
haylen test --port --config Release
haylen test --port --sanitizers thread
```

The option `--port` of `haylen test` checks the mechanism of [ports](../platform/ports.md) on this machine. It configures the engine with `HAYLEN_PORT_DIR` set to `engine/tests/data/port` in `build/engine/<host>-port-<config>`, builds the player `haylen` of that port and plays `engine/tests/data/port-app` on it. The port replaces the platform layer and the services with a runtime that plays the app without a window, and draws through a device of the API `port` built on `gpu::NullDevice`, so every call of the engine meets the checks of the contract. Its shader tool gives every shader package of the engine a `port` target, which the device runs. It runs threads with the `PUMP` loop of Varn, which its frames pump, and its audio output reads a period of sound after each frame. With `--sanitizers thread` the port builds and plays under ThreadSanitizer in a tree of its own, which checks the worker threads of the pumped loop.

The app fails the run with the status `1` when `haylen.platform` is not `'test-port'`, when the operating system of `haylen.system` is not `'port'`, when `haylen.graphicsApi` is not `'port'`, when `io.popen` starts a program or `ffi.cast` makes a callback of a Lua function, which the test port refuses, since it allows neither `processes` nor `executableMemory`, or when the module `process` does not run on the external driver of the test port. It also fails when a trace shows its jobs on the lane of the frames instead of a worker of the pools, and when its audio output reports another latency than the one of the output of the port. The runtime fails it too when the app does not quit within 600 frames, such as an app stuck on the error screen, and when it played no sound through the output of the port. Otherwise the app draws its frames of shapes, sprites and text until its sound plays, and quits with the status `0`. The tooling side of the same proof is [the proof of the extension points](#the-proof-of-the-extension-points).

## The error screen check of the web

```sh
haylen test --target web
haylen test --target web --graphics-api webGl2
```

A web page writes the clipboard only through the asynchronous clipboard API of the browser, which may refuse it, and a restart from the error screen creates a new GPU device, which WebGPU hands over only in a later turn of the event loop of the page. So `haylen test --target web` first runs this check in a browser:

1. It builds the release site of the app `engine/tests/data/web-error-screen` through the web backend, which clears the canvas to magenta and stops with an error when the key E is pressed, and serves it.
2. The driver `engine/tests/web/error-screen-check.mjs` opens the page in a headless Chrome that lets the page write the clipboard. Like the [GPU tests of the web](#the-gpu-tests), every browser of the check draws WebGPU and WebGL2 through SwiftShader, so both start on a machine without a GPU. The driver decodes its screenshots itself, so they never touch the GPU of the page.
3. The page decodes a screenshot of itself through an `OffscreenCanvas` once, as a page that embeds an app and draws into a canvas of its own does, and the app must draw on with the device it started with. The check fails when the page logs a lost GPU device at any moment from its start until a few seconds after that draw.
4. The driver stops the app and presses C on the error screen. The clipboard must then hold the report of the error.
5. It presses R, and the app must start again and draw its magenta. Then it stops the app again, finds the restart button in a screenshot of the page and clicks it, with the same result.
6. Then a browser that refuses every write of the clipboard and one without the clipboard API open the page. The copy must warn in the log of the page and leave the clipboard alone, and R must still bring the app back.
7. Every page opens twice, with `?graphicsApi=webGpu` and with `?graphicsApi=webGl2`, and the app must draw through the API that the address names, since each restart makes a new GPU device of that API. With `--graphics-api webGpu` or `--graphics-api webGl2`, every page opens once, with that API, and the pages of the wake lock check, the fullscreen check, the plugin check, the editor check and the memory check draw through it too. Without it, those pages draw through the first API that starts.
8. Last, a page opens with `?graphicsApi=bogus`, an API the engine does not know. The app must not start, the reason must reach the log of the page and show on the page, over the splash or on the error screen, and the page must throw no exception, so a wrong address never leaves a page that waits forever. That page draws its error screen through the first API that starts, WebGPU where the browser has it, so `--graphics-api webGl2` leaves it out.

A page whose check fails, in any of the checks of the web, writes its whole log into a file of `build/logs/web-checks`, named after the page, such as `the-page-of-the-editor-check-in-the-worker-mode.log`. The error shows the last 20 lines and names that file, so a failure whose cause lies earlier in the log, such as the first failure of a page that restarts its app, can still be read.

## The wake lock check of the web

A web page keeps the screen on through the Screen Wake Lock API of the browser, which releases the lock whenever the page hides. So `haylen test --target web` then runs this check in a browser:

1. It builds the release site of the app `engine/tests/data/web-wake-lock`, whose `haylen.json` keeps the screen on from the start and whose script lets the screen sleep when the space key is pressed, and serves it.
2. The driver `engine/tests/web/wake-lock-check.mjs` opens the page in a headless Chrome and watches the locks that the browser grants and releases through a script that it adds to the page.
3. The page must take the lock, give it up when another tab hides it, take it again when it shows and release it once the app lets the screen sleep.
4. Then a browser that refuses every request and one without the API open the page, which must only warn in its log while the app runs on, without an error.

## The fullscreen check of the web

A web page goes fullscreen through the Fullscreen API of the browser, which allows it only shortly after an input of the person and settles each change later. The page puts the element that holds the canvas in fullscreen, which SDL does not follow, so the page itself tells the engine whether the app is fullscreen. So `haylen test --target web` then runs this check in a browser:

1. It builds the release site of the app `engine/tests/data/web-fullscreen`, whose keys F, L and R cover the screen, leave fullscreen and ask for both at once, and serves it.
2. The driver `engine/tests/web/fullscreen-check.mjs` opens the page in a headless Chrome and presses the keys through the debugging protocol, which the browser counts as inputs of the person.
3. After F, the promise must settle with `window.fullscreen()` already `true`, and the event `windowFullscreenChanged` must arrive. After L, the promise must settle with `window.fullscreen()` already `false`.
4. After R, the promise of the change to fullscreen must fail with the code `denied`, since the change that leaves fullscreen replaced it, which must settle with `window.fullscreen()` `false`, and the page must end out of fullscreen.

## The orientation check of the web

A phone or a tablet turns the screen for a native app, but a browser locks the orientation only where the Screen Orientation API allows it, which usually means a fullscreen page. So a page held in an orientation that the app does not take shows the turn screen of the page shell, which only a browser shows. So `haylen test --target web` then runs this check in a browser:

1. It builds the release site of the app `engine/tests/data/web-orientation`, whose `haylen.json` takes landscape and whose keys P and A lock portrait and let the screen turn freely, and serves it.
2. The driver `engine/tests/web/orientation-check.mjs` opens the page in a headless Chrome that emulates a phone with a touch screen held in portrait.
3. The turn screen `#turn` must show and ask for landscape, while the app logs that it goes on drawing frames under it.
4. Once the phone turns to landscape, the screen must go away.
5. After P, the screen must show again and ask for portrait, and after A it must go away.

## The plugin check of the web

The context that the web module of a plugin receives answers what the page offers and how a failure reaches the app, which only a browser shows. A plugin names what its web part needs from the page, such as a feature of the permissions policy, and the page fails its calls with the code `unsupported` when it lacks one. A browser governs only some features through its policy, and its policy allows no feature that it does not govern, so such a feature is left to the error of its API. An error of the page, such as a `DOMException`, carries a number as its `code`, which names no failure. So `haylen test --target web` then runs this check in a browser:

1. It builds the site of the app `engine/tests/data/web-plugins`, whose plugin requires the features `camera` and `web-share`, and serves it.
2. The driver `engine/tests/web/plugin-check.mjs` opens the page in a headless Chrome with a permissions policy that governs `camera` alone and refuses it.
3. The page must lack `camera` alone, and the check fails when it also counts `web-share` as missing.
4. The plugin throws the `DOMException` `NotAllowedError`, whose call must fail with the code `exception` and `NotAllowedError` in `data.type`.
5. The plugin requires a permission whose request ends in `prompt`, as in a browser that asks only during a tap, and the call must fail with the code `denied` and the sentence that says the system did not show its prompt.
6. The plugin requires a permission that it never registered, and the call must fail with the code `unsupported` and the sentence of Apple platforms, which names the plugin and the permission.
7. The web module of the plugin sends 40 retained and batched events of one name as it loads, before the app starts, and the first listener of the app must receive one batch of the newest 32, the events that the page keeps of each name until the first app starts.

## The editor check of the web

A website edits and runs projects through the [editor contract](build.md#the-editor-contract) of the generic web player, whose answers, records and audio output only a browser shows, and in the optimized build that ships. So `haylen test --target web` then runs this check in a browser:

1. It serves the page `engine/tests/web/editor-check.html` next to the web player of the web SDK, which is built in `Release`, in development with a storage namespace of its own.
2. The driver `engine/tests/web/editor-check.mjs` opens the page in a headless Chrome and sends requests through `Module.haylen.editor`.
3. A second tab opens the page with the same storage namespace while the first one holds it. Its `hello` answers `storage.available` as `false` with the reason, and the storage of its app raises that reason, while the storage of the first tab works.
4. The page hides the canvas with `display: none` while a project with a button of the UI runs. The app runs on, `window.framebufferSize()` answers 0 by 0 and no `windowResized` arrives, and once the canvas shows again the app hears its size and draws at it, without an error.
5. The editor empties the package, writes a project of three files in one batch and runs it, and the answer of `run` carries the revision of the batch and the app.
6. It saves a valid module and then a module with a syntax error, which the answer of `applyChanges` rejects with an error record of the code `syntax`, the phase `reload`, the file and the line. Saving the text that runs again restores the module, and the app resumes.
7. A batch changes a module, a font that the UI and the app use, a removed module that no code requires, a text file under `source/` and a JSON file that nothing loaded. The report gives each file its change with a reason: the module, the font and the removed module apply in place, the text file is ignored and the JSON file waits for its next load, and the app does not restart.
8. A batch whose remove finds no file fails with `missingFile` and a path outside the package with `invalidPath`, and neither makes a revision.
9. A file larger than the budget of the project and a batch of more files than it allows fail with `projectBudget`, and bytes that are not a zip archive fail `loadZip` with `package`.
10. An update that never ends, inside a `pcall` that catches every error, stops through the execution budget with the code `executionBudget` and the callback `update`, while the page goes on answering. So does an update whose finalizer never ends.
11. The editor pauses the app, whose console line then waits for the `resume`, and inspects the globals of the app, runs it again in place four times while its looping sound opens the audio output, and stops it while the output may still open.
12. A project plays its tone and leaves a timer and a task that wake after three seconds, and the editor runs another project three times before they wake. Afterwards one audio context and one connected processor of the output are left, and neither the timer nor the task of the first run runs after the first run ended.
13. The editor disposes of the runtime, and a later request fails with `disposed`. The page must log no error of its own during the whole check, such as one of the audio output.
14. The page loads again with `server` in its address, which names a development server in `Module.haylen.developmentServer` without setting `Module.haylen.development`. Its `hello` reports neither `developmentReload` nor `cancellation`, and the project that the editor runs takes the hooks of Lua with `debug.sethook`, which development refuses, as the editor reads with `inspect`, so the app runs outside development and never connects to the server.

The check then runs again in the [Worker mode](build.md#hosting-the-runtime), on a page whose address asks for it with `hosting=worker` and with the mode `worker` of the driver. There `hello` reports `workerHosting`, and more parts run:

1. Before the steps above, the check makes the browser refuse every audio context and runs a project that plays a sound. The page tells the engine, and `audio.outputState()` of the app answers `unavailable`.
2. The editor runs a project that counts the presses of the space key and of the left mouse button, and the browser clicks the middle of the canvas and presses space. The page posts both to the worker, and the console of the app reports one press of each, with the click at the middle of the framebuffer.
3. A project reads the first controller, which the page reports from a controller of the standard mapping that the check puts in place of `navigator.getGamepads`, and the console of the app reports its name, the south button down and the right trigger pulled all the way.
4. A project shows a button of the UI, and the check activates the element of the button in the mirror of screen readers on the page, which the app hears as a click.
5. The page creates the context of a plugin whose web module answers a method, opens a screen and pushes a video stream and an audio stream, and a project of the plugin calls the method, opens the screen and shows the stream, whose frames reach the app.
6. A project plays the clip of `engine/tests/data/video`, which the driver hands the page, and the app sees its pictures.
7. After the dispose, the page loads again and runs a project whose update never ends under an execution budget of ten minutes, longer than the check waits. The heartbeat of the worker falls silent while the page goes on answering, and `terminate()` ends the worker, rejects the request that waited with `terminated` and makes every later request fail with `terminated`.
8. The page loads a third time with `hold=1` in its address, so `Module.preRun` holds the start of the worker with a dependency of `Module.addRunDependency`. The editor calls `terminate()` before the worker exists, which rejects the request that waited with `terminated`, and once the check releases the dependency no worker starts and the canvas stays with the page.
9. The page then loads with `server` in its address, as the last step above does, and the app in the worker runs outside development too.

## The memory check of the web

A web page reads content through a worker and keeps records in memory within a budget, which only a browser shows. So `haylen test --target web` then runs this check in a browser:

1. It copies the app `engine/tests/data/web-memory` into `build/tests/web-memory`.
2. It writes a file of 16 MiB and one of 384 MiB of random bytes into its content, which `haylen.json` delivers on demand.
3. It builds the release site of the app in the Release configuration and serves it.
4. It opens the page in a headless Chrome: the one that the environment variable `HAYLEN_CHROME` names, or else the one of the machine.
5. The driver `engine/tests/web/memory-check.mjs`, which the Node of the Emscripten SDK runs, follows the page and its workers over the debugging protocol. Meanwhile the app prefetches the large file and reads a small asset. The driver reports the bytes they received, the peak of the memory of WebAssembly, and the array buffers that they keep after a collection.

The check fails when the page did not download the file, when the memory of WebAssembly grew past half of the file, or when more than 64 MiB of array buffers stay. A page that holds what it downloads would do that.

Then it opens the page again in a browser whose page finds no private file system, which the driver removes before the page loads. That page must keep the file of 16 MiB in memory and refuse the large one for want of room, or the check fails. An Emscripten SDK without Node stops the check with a message to install it again with `haylen engine tools --emscripten`.

## The screens check of the web

A web page sees the screens other than its own through the Window Management API of the browser, which shows them only once the person allows the permission `window-management`, and only shortly after an input of the person. So `haylen test --target web` runs this check in a browser:

1. It builds the release site of the app `engine/tests/data/web-screens`, which calls `display.requestEveryScreen()` when the space key is pressed and logs the answer, and serves it.
2. The driver `engine/tests/web/screens-check.mjs` opens the page in a headless Chrome, sets the permission through the debugging protocol and presses the key, which the browser counts as an input of the person.
3. A browser that grants the permission must let the app see every screen, and one that denies it must fail the request with the code `denied`.
4. A browser without the Window Management API must fail the request with the code `unsupported`.

## The canvas check of the web

The canvas of a page fills the page at every density and follows it, which only a browser shows. SDL measures the CSS size of the canvas when its window opens, and the window of a graphics API that could not start closes before the window of the next API opens on the same canvas. So `haylen test --target web` then runs this check in a browser:

1. It builds the release site of the app `engine/tests/data/web-canvas`, whose window in `haylen.json` is smaller than the page and not resizable, and which logs the size of its framebuffer whenever it changes, and serves it. The page decides the size of the canvas, so a window that the player may not resize on a desktop follows the page like any other.
2. The driver `engine/tests/web/canvas-check.mjs` opens the page in a headless Chrome that emulates a desktop window of 1440 by 900 points at density 2, on the API of `--graphics-api` or on the first API that starts. Before the page loads, it keeps the media queries of the resolution that the page makes.
3. The canvas must cover the whole page with a drawable of every pixel of the page, and the app must log that framebuffer. The same must hold after the page shrinks to 1200 by 760 points, and after it moves to a screen of density 1. The debugging protocol changes the density without the change of the resolution that a browser reports when a window moves to another screen, so the driver sends that change to the media queries that it kept.
4. Then a browser that offers no WebGPU adapter opens the page without a graphics API in its address. The page must fall back to WebGL2 and pass the same steps.
5. Then the page opens with `?hosting=worker` and must pass the same steps in the Worker mode, where the app logs its framebuffer from the worker that draws into the canvas.
6. Last, a browser that offers no WebGPU adapter and no WebGL2 context on the canvas of the app, while the loader of the page still finds WebGL2 on a canvas of its own, opens the page, whose splash must show the failure that the runtime reports, that no graphics API could start, instead of waiting for an app that never starts.

## The text input check of the web

A tap or a click on a field of the UI focuses the hidden element of the page for that field at once, inside the gesture, while the engine starts to edit the field a few frames later. A test tool, a pen or a remote desktop presses and releases at once, and the person types right after. So `haylen test --target web` then runs this check in a browser:

1. It builds the release site of the app `engine/tests/data/web-text-input`, which presents a sheet with a text field and a secret field far apart, whose surface takes the presses between them, and logs what both fields hold whenever one changes, and serves it.
2. The driver `engine/tests/web/text-input-check.mjs` opens the page in a headless Chrome that emulates a phone with a touch screen. It taps the first field with a touch that starts and ends at once and types `ana` right after, then taps the second field the same way while the first one edits and types `pw`.
3. The app must log that the fields hold `ana` and `pw`, so each tap started the editing of its field and the keys typed before the engine edited the field reached it.
4. Then a desktop window opens the page and does the same with the mouse, which rests on the surface of the sheet between the fields before each click that moves and presses at once.

## The gamepads check of the web

A browser lists its gamepads through the Gamepad API by their index and tells the page when one connects or disconnects, and the engine gives every gamepad the slot it takes when it connects and keeps it there while it stays connected. So `haylen test --target web` then runs this check in a browser:

1. It builds the release site of the app `engine/tests/data/web-gamepads`, which logs what the first two gamepad slots hold whenever that changes, a free slot or the face button that the gamepad in it holds down, and serves it.
2. The driver `engine/tests/web/gamepads-check.mjs` opens the page in a headless Chrome whose Gamepad API it replaces before the page loads, so the driver connects and disconnects gamepads the way a browser reports them.
3. It connects two gamepads, which the app must see in two slots, and then the first one presses the south button and the second one the east button, and the app must see each one in its own slot.
4. It disconnects the first gamepad, and the app must see its slot free while the second one keeps its slot. Then it connects the first one again and presses its south button, and the app must see it back in its slot.
5. Then it runs the same steps on a page in the Worker mode, whose page reads the gamepads and hands them to the worker.

## The loading check of the web

The page of an app shows its splash while it downloads, and a page that loads out of order still starts, so only a browser shows that the splash told the truth. So `haylen test --target web` last runs this check in a browser:

1. It builds the release sites of the apps `engine/tests/data/web-loading`, whose page is the page of the template with its logo, and `engine/tests/data/web-loading-bar`, whose `platforms.web.files` give it an `index.html` without `#splash-logo`. It also serves the web player of the web SDK with the zipped package of `web-loading` next to it and opens its default shell of `haylen_add_app`, `haylen.html?package=app.zip`, as the page of a CMake project.
2. The driver of [the start check of an app on the web](#the-start-check-of-an-app-on-the-web), `engine/tests/web/app-start-check.mjs`, opens each page in a headless Chrome on the API of `--graphics-api`, or on WebGPU. Before any script of the page runs, it adds a script that records every state of the splash as it changes, and once the app started it reads when each file of the page downloaded from the resource timing of the page and which style sheet declares each variable of the splash.
3. The page must start the app as the start check demands, and its percentage must only grow and read 100% when the splash ends, while a splash that knows no size yet shows no percentage.
4. The page with its logo must show its splash with the logo from its first paint, and its logo must arrive before `haylen.wasm` and the files of the release start to download.
5. The page without `#splash-logo` must show the bar with no image in its splash.
6. Every page, the default shell among them, must load `haylen-splash.css` and `haylen-splash.js` of the engine, whose style declares every variable of `engine/platform/web/haylen-splash.css`, and its other style sheets may only change those variables, so a CMake project and a site of the backend show the same splash with the same variables.

## The start check of an app on the web

```sh
haylen test --target web --app samples/tests
haylen test --target web --app samples/tests --config Release
haylen test --target web --app samples/tests --config Release --graphics-api webGl2
```

An app can build and pass its verification and still stop at its start in a browser, such as a protected release whose first scene reads a file that is not on the device yet. Only a browser shows that, so the option `--app` of `haylen test` opens the page of an app and follows its start:

1. It builds the site of the app of the folder through the web backend in the configuration of `--config`, `Debug` by default, and verifies it. A `Release` build needs the keys of the app, which continuous integration gives through `HAYLEN_KEYS_DIR`, and the content tool of the desktop SDK of this machine, as [engine SDKs](build.md#engine-sdks) describe.
2. It serves the site on a free port of this machine with the static server of `haylen serve`.
3. The driver `engine/tests/web/app-start-check.mjs`, which the Node of the Emscripten SDK runs, opens the page in a headless Chrome of its own whose WebGPU and WebGL2 draw through SwiftShader, as in [the error screen check](#the-error-screen-check-of-the-web). It follows the console of the page and of its workers over the debugging protocol.
4. The check passes once the app logs `The app draws through "<api>".` with the API of the address, the splash ends, which happens only after the first complete frame of the app, and three more seconds pass without an error. The splash must also have loaded in order, as in [the loading check of the web](#the-loading-check-of-the-web): a percentage that only grows and reads 100% when the splash ends, a logo that arrives before the runtime and the package start to download, and a page without `#splash-logo` that shows the bar alone.
5. It fails with the reason and the last lines of the console when the page throws an error, when the app shows its error screen, when the splash shows that the start failed, when the console holds an error, such as one that the engine logs, when the app draws through another API, or when the app does not draw its first complete frame within 180 seconds. The page prints the warnings of the engine as errors of its console, so the driver reads the level that the engine writes in each of its lines, and a warning of the engine does not fail the check.
6. The page opens twice, with `?graphicsApi=webGpu` and with `?graphicsApi=webGl2`, or once with the API of `--graphics-api`. Each page has a browser of its own, and the browser and the server stop when the check ends, also when it fails.

## The start check of an app on Android

```sh
haylen app sign samples/tests --target android
haylen test --target android --app samples/tests --config Release
haylen test --target android --app samples/tests --device emulator-5554
```

An Android app can build and still stop as it opens, such as a library of the app that lacks the JNI function of a native method, which Java looks up only when it first calls it. Only a device shows that, so the option `--app` with `--target android` installs an app and follows its start:

1. It picks the device of `--device`, the only one connected or else an emulator of the first virtual device, which it starts without a window, as for [the GPU tests](#the-gpu-tests).
2. It builds the app of the folder for the ABI of that device in the configuration of `--config`, `Debug` by default, and verifies it. A `Release` build signs with the upload key of the app, which `haylen app sign --target android` creates, and needs the keys of the app and the content tool of the desktop SDK of this machine, as for [the start check of an app on the web](#the-start-check-of-an-app-on-the-web).
3. It installs the APK, clears the log of the device and starts the app from its launcher intent.
4. Every second it reads the log of the engine and the errors of the runtime of Java. The check fails with the reason and the last lines of the log when Java reports a crash, such as an `UnsatisfiedLinkError`, when the engine logs an error, such as the report of its error screen, when the process of the app ends, or when the app does not log `The app draws through "<api>".` within 180 seconds.
5. It passes once the app has run ten more seconds after that line without any of those, and it uninstalls the app and shuts down an emulator that it started, also when it fails.

## The quit check of an app on a Mac

```sh
haylen test --target macos --app samples/tests
haylen test --target catalyst --app samples/tests --config Release
```

An app that runs well can still keep its process after the person closes it, or crash as it ends, and only a real window on a Mac shows that. So the option `--app` with `--target macos` or `--target catalyst` builds an app and quits it the ways a person does:

1. It builds the app of the folder for the processor of this Mac in the configuration of `--config`, `Debug` by default, and verifies it.
2. It starts the app and waits until its window shows, for 120 seconds at most, and three seconds more. Then it presses the close button of the window.
3. It starts the app again and quits it with the quit event that the Dock and logging out send.
4. Each time the process of the app must end with the status 0 within ten seconds. The check fails with the reason and the last lines of the output of the app when the app stops before the check quits it, ends with another status, crashes or keeps running, and it ends a process that it left running.

The check reaches the window through the accessibility of macOS. So the app that runs it, such as the terminal, needs the permission "Accessibility" in "Privacy & Security" of System Settings, and the check names that setting when macOS refuses it. The app comes to the front while it runs, so the check runs on a Mac that nobody uses at the time, such as a machine of continuous integration.

## The test project

The app `samples/tests`, Haylen Tests, holds a test of every feature of the engine, from sprites to plugins, in categories with a code per test, as [its README](../../samples/tests/README.md) lists. A person runs it on every platform, with `haylen app run samples/tests` on the desktop. Its menu runs one test at a time, or every test one after the other.

The headless player runs it without a window, as every platform runs it, so a broken test shows up without a device. The Native libraries tests load the test library of the engine, which the target `haylen-native-test` builds next to the headless player and the desktop player:

```sh
haylen engine build --cmake-target haylen-headless --cmake-target haylen-native-test
build/engine/macos-debug/bin/haylen-headless samples/tests --frames 60000
```

The executable `haylen-headless` builds with the player on desktop platforms. It runs any app package on the headless host at 60 frames per second of real time, so asynchronous work such as decoding and file reads finishes as it does on a device. It prints the log. It stops when the app quits, when an error stops an app that cannot recover, or after the frames of `--frames`. With `--dev` it runs a package folder in development, like the player. So a file saved while it runs reloads as [hot reload](../core/lua.md#hot-reload) describes, and the log shows what each save did. The apps keep their user data in a folder of the first app under the temporary folder of the system. A test that plays an app through `HeadlessPlayer::run` names a folder of its own in `dataDirectory`, so tests and checkouts that run at the same time never share preferences or storage.

The headless player exits with 1 when an error stopped the app, even one that the app went back from, or when the app did not quit in time. Otherwise it exits with the status that the app quit with, which `haylen.quit({status = 1})` sets and which is 0 by default, as the [reference](../lua-api/haylen.md#haylenquitoptions) describes.

On the headless platform the test project runs every test that supports the platform for 2 seconds each:

- It writes `[CODE] Running`, `[CODE] Passed`, `[CODE] Failed: <message>` or `[CODE] Failed to load: <message>` for each test. A check of the results of a test that settles on a failure fails the test too.
- It goes back from every error with `haylen.recover()`.
- It ends with a summary, and quits with the status 1 when any test failed.

So the headless player exits with 1 when a test raised an error, failed a check or its scene failed to load. A test that needs a person, a device or a native part that the headless host does not load lists `headless` among its unsupported platforms in its manifest.

The variable `HAYLEN_TESTS_SHARD` of the headless player, such as `HAYLEN_TESTS_SHARD=2/4`, runs one part of the automatic run, so several machines run the project side by side. Whole categories go to the shards, the category with the most tests first, each to the shard with the fewest tests so far, so the shards take about the same time and together run every test once. Every test starts from the progress screen alone on the stack and restores what it changed, so it passes whichever tests ran before it.

## The tests of the Android libraries

The Java classes of the `haylen` library have tests of their own in the Gradle project of `engine/platform/android`. The tests of `haylen/src/test` need only Java, such as the one of the swipe of a touchpad, and run on this machine. The instrumented tests of `haylen/src/androidTest` need Android, such as the ones of the tree of accessible elements, and run on a device or the emulator. The command `haylen test --libraries --target android` runs both:

```sh
haylen test --libraries --target android
haylen test --libraries --target android --device emulator-5554
```

It builds the player library `libhaylen.so` for the ABI of the device in `build/engine/android-library-tests-<abi>-debug`, since the instrumented tests reach its native methods. It takes the device that `--device` names or the only one connected, or else it starts an emulator of the first virtual device without a window, as [the GPU tests](#the-gpu-tests) do, and shuts it down at the end. Gradle runs the tasks `:haylen:testDebugUnitTest` and `:haylen:connectedDebugAndroidTest` on that device alone, through `ANDROID_SERIAL`. It installs the test app, runs it and uninstalls it, and writes the reports into `gradle/haylen/reports` of the tree.

## The UI tests

The UI tests drive an app the way a person does: they tap, drag, click, type, press the remote of a TV and the back button of Android, turn the device, answer the prompts of the permissions, tap notifications, go home, close the app and open it again from a notification. No person takes part, so every check of a device runs on its own, on a simulator, an emulator, a device of this machine, a device of [Device Farm](hardware-testing.md#real-devices-on-device-farm) or a Mac that runs nothing else, such as a runner of CI.

```sh
haylen test --ui samples/tests --target ios-simulator --device "iPad Pro 13-inch (M5)"
haylen test --ui samples/tests --target tvos-simulator --device "Apple TV 4K (3rd generation)"
haylen test --ui samples/tests --target visionos-simulator --device "Apple Vision Pro"
haylen test --ui samples/tests --target ios --device <name or UDID>
haylen test --ui samples/tests --target tvos --device <name or UDID>
haylen test --ui samples/tests --target macos --ui-test MacTextInputTests --ui-test KeyboardTests
haylen test --ui samples/tests --target catalyst --ui-test MacTextInputTests --ui-test KeyboardTests
haylen test --ui samples/tests --target android
haylen test --ui samples/tests --target windows
haylen test --ui samples/tests --target android --device-farm "Google Pixel 9"
haylen test --ui samples/tests --target ios --device <name or UDID> --ui-test CameraTests
```

A simulator, the emulator and the browser carry the checks, and a device runs only what they cannot show, such as the camera. The option `--ui-test` names a class of the tests to run alone and repeats, so a device runs only the classes that need its hardware.

The class `SecondDisplayTests` of the test project opens the scoreboard of `PLT-009` on an external display. A simulator has one only once `xcrun simctl io <device> screenConfig --display=external power on` turns it on before the run, and the test skips itself without one. The class `WindowDisplayTests` runs on visionOS alone, where the window of the app is its one display: it resizes the window through `window.setFrame` in `PLT-008` and waits for the `displayChanged` of the window.

An app keeps its UI tests in its folder `ui-tests`, which is not part of its package: XCUITest cases in Swift in `ui-tests/apple`, which derive from `HaylenUITestCase`, UI Automator tests in Kotlin in `ui-tests/android`, which derive from `HaylenUiTestCase`, and pytest classes in Python in `ui-tests/windows`, which derive from the `HaylenUiTestCase` of Windows. The GUIs of the app expose their components through the accessibility tree, so a test finds a button or a label by the text it shows, which is the accessibility label on Apple platforms, the content description on Android and the name of the element of UI Automation on Windows:

```swift
import XCTest

class MenuTests: HaylenUITestCase {
    func testATapOnACategoryOpensItsTests() throws {
        tap("Sprites")
        waitFor(element(matching: "SPR-001\\s+Sprite basics"))
        try saveScreenshot("sprites-category")
    }
}
```

```kotlin
package com.haylen.uitests

import org.junit.Test

class MenuTests : HaylenUiTestCase() {
    @Test
    fun aTapOnACategoryOpensItsTests() {
        tap("Sprites")
        waitFor("SPR-001  Sprite basics")
        saveScreenshot("sprites-category")
    }
}
```

A test class starts the app somewhere through its launch arguments, which the app reads with [`haylen.launchArguments`](../lua-api/haylen.md#haylenlauncharguments). The test project opens the test that `--test <code>` names, so its UI tests start on the test they check. A test that opens another test through the search of the menu calls `openFoundTest`, which ends the editing with a tap on the caption of the menu and waits until the keyboard is gone before it taps the result, since XCUITest never sees the animations of the keyboard go idle when a field takes the keyboard back while it is still hiding.

### Apple platforms

The command `haylen test --ui <app>` with an Apple platform runs these steps:

- It builds the app for the target of the platform through the Apple backend and verifies it, as `haylen app build` does, in the configuration of `--config`, `Debug` by default, against the Release SDK of the target.
- It generates the runner from `engine/tests/ui/apple/project.yml` with the pinned XcodeGen into `build/engine/<platform>-ui-tests`, with the tests of the app. The Info.plist of the runner names the app it drives and the folder of its screenshots, so the runner needs nothing from the command that runs it. Its schemes capture the screen of a failure as screenshots instead of a screen recording, since the test manager of iOS 17 ends when Xcode asks it for a recording.
- On a simulator it boots the simulator that `--device` names without a window, or else a booted one or the first iPhone, Apple TV or Apple Vision Pro, builds the runner with `xcodebuild build-for-testing` and installs the app. An iOS simulator that it boots is ready once SpringBoard reports in its unified log that the notification center loaded its apps, since an app that installs before that report never shows a notification and its requests for notifications hang or fail. A busy Mac delays the report for minutes after the boot, as a runner of CI does, and the run fails with that reason when the report never comes within 15 minutes. A wait that ends before the report says why, with the state of the simulator: the simulator stopped and the Mac lists it as `Shutdown`, or its log could not be read while it still runs. The report is the record `notificationSourcesDidInstall` with `initialLoad=1` that SpringBoard writes under the subsystem `com.apple.UserNotifications`, which `AppleSimulators.NOTIFICATION_SOURCES` finds with `log show`. It is no API of Apple. Xcode documents no signal that the notification center loaded its apps, and `simctl bootstatus`, the one documented wait, returns once the boot finished, minutes before that. So the wait reads that record. If a later iOS stops writing it or writes it in other words, every run that boots an iOS simulator waits the 15 minutes and fails with the sentence that its notification center did not load its apps, while a simulator that was booted before the run takes the app at once. The predicate of `AppleSimulators.NOTIFICATION_SOURCES` then follows the new record.
- On a device, `ios`, `tvos` or `visionos`, it builds the runner for the device with the development team that signed the app, which Xcode makes the profiles of, and installs the app with `devicectl`. The device stays unlocked during the run. iOS runs UI tests on an iPhone or an iPad only once the person enabled UI Automation with the passcode of the device, which no tool can do for them, so turn on `Enable UI Automation` in Settings > Developer on the device once, and a run that iOS stops for it says so. tvOS launches no app while the Apple TV sleeps, so `HaylenUITestCase` presses an arrow of the remote before it launches the app, which wakes the Apple TV and moves only the focus of the screen in front. The Home button would wake it too, but tvOS acts on it a moment later and sends the app that just launched to the background. Each test launches the app itself, so no person opens it.
- On an iOS simulator it turns off the preference `AutomaticMinimizationEnabled` of the domain `com.apple.keyboard.preferences` while the tests run and gives it back the value it had afterwards. A simulator reports the keyboard of the Mac it runs on as a hardware keyboard, and iOS then shrinks its own keyboard to its bar below the screen, so a test that types as a person does on a phone finds no key to tap. A runner of CI, which has no keyboard, shows the keyboard either way.
- It runs the tests with `xcodebuild test-without-building`, which prints each test and each failure. A test that runs longer than 10 minutes stops and fails.
- On a simulator it relays the log of the app meanwhile and fails when the engine logged an error, even when every test passed, so a layout that leaves the drawable behind the window fails the run. The level of a line is the level that its record names, such as `[warning]` or `[error]`, because the unified log has no type for a warning and gives it the type of an error, so a warning never fails the run. A device gives the Mac no stream of its log, so there the checks of the tests are the results.
- Each run writes its results into a folder of its own, `build/engine/<platform>-ui-tests/results/<time>-<device>`, such as `results/2026-11-27-03-04-05-apple-tv-4k-3rd-generation`, which holds the result bundle `tests.xcresult`. A run that passes removes the folder. A run that fails keeps it, so no later run replaces the results of a failure, with `run.json`, which names the target, the device, the classes that `--ui-test` asked for, empty for every class, the tests that failed and the error of the run.
- On a simulator, the moment xcodebuild reports a failure, the run samples every thread of the app with `sample` for 3 seconds into `sample-<n>.txt` of that folder, while the app is still in the state that failed the test, so an app whose frame thread stopped shows where it waits. The processes of a simulator run on the Mac, which samples them.
- When the boot, the wait or the tests fail on a simulator, the folder also keeps the diagnostics of the simulator: `simulator.json` with the state it had as the run ended, `simulator.log` with its unified log since the run began, read with `log show -D` from the log store in its data folder, which the Mac reads also once the simulator shut down, `core-simulator.log` with what the service of the simulators wrote in `~/Library/Logs/CoreSimulator/CoreSimulator.log` meanwhile, and `crash-reports` with the crash reports of `~/Library/Logs/DiagnosticReports` that the Mac wrote meanwhile for processes of the simulator. So a run that nobody watched tells what the system did, such as a daemon that never answered the app or a simulator that shut down.
- It copies the screenshots back from a device, uninstalls the app and the runner, and shuts the simulator down when it booted it, unless the simulator already stopped, so the failure that its stop caused stays the error of the run.

With `--target macos` or `--target catalyst` the app is an app of this Mac, and the run takes these steps instead:

- It builds the macOS or the Mac Catalyst app for the processor of this Mac. A Mac installs no app for the tests, so the Info.plist of the runner also names the bundle that the run built, and `HaylenUITestCase` launches the app from it with `XCUIApplication(url:)`.
- It builds the `macOS` scheme of the runner, a UI testing bundle of the Mac, for this Mac, and runs its tests there. A Mac Catalyst app is an app of the Mac, so the same runner drives both, and the tests of the Mac compile with `#if os(macOS)`.
- XCUITest drives the apps of a Mac only in the automation mode of macOS. A machine of CI turns it on once without the password of a person with `sudo automationmodetool enable-automationmode-without-authentication`, as the `apple-mac-ui` job does, and on any other Mac it asks for the password of the person.
- The clicks and the keys of the tests reach the app in front, so the Mac runs nothing else meanwhile. The tests run on the runners of CI, never on a Mac that a person is using.
- It runs the tests into the result bundle `tests.xcresult` of the folder of the run in `build/engine/<target>-ui-tests/results`, as on the other Apple platforms, and then exports the screenshots, the attachments that the tests added, into `ui-tests/<target>` of the build folder of the app under the names the tests gave them, also when the tests failed. The result bundle keeps them too, and an export that fails after failed tests only warns, so the run still fails with the failure of the tests.
- XCUITest presses a key only once. A test that holds a key, such as Backspace that repeats, calls `holdKey(_:repeats:)`, which writes a line to its output, and the run, which reads the output of the runner, posts the key down, its repeats and the key up into the events of the system with `CGEventPost`, each repeat marked as one, as a held key arrives. XCUITest also types the characters of a text, which reach the field without the input method of the Mac, so a test of an input method calls `pressKeys(_:)` with the virtual key codes of the keys, and the run presses them one after the other as a person types. macOS lets a process post such events only once the app that runs the tests is allowed in Accessibility of Privacy & Security, as [the quit check](#the-quit-check-of-an-app-on-a-mac) needs too, and the run fails with that sentence otherwise.
- The runner of the Mac runs in the sandbox of macOS, which keeps the input sources that a process turns on or selects to that process. A test that types through an input method, such as the Japanese one of `MacTextInputTests`, calls `useInputSource(_:)`, which writes a line to its output, and the run selects the input source with the Text Input Sources of Carbon, turning on first its input method and the source when the Mac has them off, since macOS selects an input mode only once its input method is on. The run then writes the identifier of the source into the file `input-source` of `build/engine/<target>-ui-tests`, which the Info.plist of the runner names and the test waits for, since the sandbox lets the runner read files. An app in front keeps typing through the input source it had when it came to the front when another process in the background selects one, even in a native field that takes the focus after the change, while a person who switches from the menu bar or with Control+Space switches the app in front. So the test then starts the app again, which comes to the front with the new source. The field of the engine is a native text view that becomes the first responder each time a field starts editing, with the input context that AppKit gives it, so it types through the source of the app as every native field does. The sandbox also keeps the settings of the input methods from the runner. A test that types through an input method whose result depends on a setting of the Mac calls `setInputMethodPreference(_:of:to:)` first, which writes a line to its output, and the run sets that boolean in the domain of the settings of the input method with the preferences of Core Foundation. The Japanese input method of macOS turns on its live conversion by default, which turns the kana into a word of its dictionary while they are typed, so `MacTextInputTests` turns it off with the key `JIMPrefLiveConversionKey` of `com.apple.inputmethod.Kotoeri` and expects the kana. The run answers the lines of a test in order, so the input method reads the setting once the test selects the input source and starts the app again. As the test ends, the run gives the preferences their values back, selects the input source that was current before, turns off what it turned on and empties the file, and it does the same when the run ends.

The class `HaylenUITestCase` starts the app again for each test, with the launch arguments of its class, and gives the tests these helpers:

| Helper | What it does |
| --- | --- |
| `launchArguments` | The launch arguments of the app, which a test class overrides, empty by default. |
| `resetResources` | The resources, such as `.camera` or `.location`, whose authorization the app loses before it starts, so their prompts show again whatever a test before answered. The authorization of notifications resets only when the app installs again, which each run does. |
| `element(_:)`, `element(matching:)`, `element(startingWith:)` | The first element of the app whose label is the text, matches the regular expression or starts with the text. |
| `waitFor(_:)`, `tap(_:)` | Waits until an element exists, and taps the element with the text on every platform but the Apple TV, which has no taps. |
| `activate(_:after:)` | Presses a component of a GUI the way the person does: a tap, or on the Apple TV the arrows that the test names and then the select button of the remote. The focus of a GUI belongs to the engine, which XCUITest does not read, so the arrows take the focus from the component that holds it to this one, and the other platforms ignore them. |
| `activate(_:)` | Presses a native view the way the person does: a tap, or on the Apple TV the select button once `focus(_:in:)` moved the focus of UIKit onto the view. |
| `focus(_:in:)` | Moves the focus of UIKit onto a native view of the app or of the system UI over it, pressing the arrow that points from the view that holds the focus toward it. |
| `waitUntil(_:_:)` | Waits until a condition holds, and fails with the message when it never does. |
| `saveScreenshot(_:)` | Saves a picture of the window of the app, never the whole screen, in `ui-tests/<platform>` of the build folder of the app. The runner of the Mac runs in the sandbox of macOS, which lets it write only inside its own container, so there the picture is an attachment of the result bundle of the run, which `haylen test --ui` exports into that folder with `xcresulttool`, also when the tests failed. |
| `answerAlert(_:)` | Answers the alert of the system over the app, such as the prompt of a permission, with `.allow`, `.deny` or `.allowWhileUsing`. The device writes the buttons in its own language and always in the same order, so the answer is the place of its button among the choices of the prompt. |
| `simulateLocation(_:)` | Makes the simulator or the device report a place until the test ends, so a test of the location knows what to expect. A device keeps a simulated place after the run otherwise, with the time zone that the place sets. |
| `typeOnKeyboard(_:)` | Types the text on the software keyboard of the system one key at a time, as a person does. Each key waits until it is on the screen and takes a tap, since the keys are in the tree of the app before the keyboard shows, and the helper fails with the place of the key and of the keyboard when it never does. The first time the keyboard shows on a device, such as a new simulator of CI, it covers its keys with its introduction of typing by sliding the finger, `UIContinuousPathIntroductionView`, which the helper closes with its one button, as a person does, before it types the next key once the introduction is gone. |
| `tapNotification(containing:)` | Taps the banner of a notification over the app, the Home Screen or another app, and waits until the app is in front. |
| `goHome()` | Sends the app to the background through the Home Screen. |
| `setMultitasking(_:)` | Chooses Full Screen Apps, Windowed Apps or Stage Manager in the settings of iPadOS, and returns the mode it replaced, so a test puts it back. |
| `arrangeWindow(_:)` | Picks an arrangement of the window controls of iPadOS, such as `Left`, `Right` or `Fill`. |
| `resizeWindow(by:)` | Drags the bottom right corner of the window of the app, which resizes it. |
| `turnDevice(_:)` | Turns the iPhone or the iPad to an orientation and waits until the window of the app turns with it. |
| `holdKey(_:repeats:)` | On a Mac, holds the key with a virtual key code of the Mac down for a number of repeats after its first press, which the run posts for the test. |
| `pressKeys(_:)` | On a Mac, presses keys by their virtual key codes one after the other as a person types, which the run posts for the test, so the input method of the Mac reads them. |
| `setInputMethodPreference(_:of:to:)` | On a Mac, sets a boolean preference of an input method by its key and the domain of its settings until the test ends, which the run sets for the test before a later `useInputSource(_:)`. |
| `useInputSource(_:)` | On a Mac, selects an input source by its identifier until the test ends, which the run selects for the test, and starts the app again on it. |

A test closes the app with `app.terminate()`.

The runner compiles the tests in the Swift 6 language mode. The class `HaylenUITestCase` runs on the main actor, as `XCUIApplication` does, so a test that prepares or cleans up more overrides `setUp() async throws` and `tearDown() async throws` and calls them on `super` with `try await`.

### Android

The command `haylen test --ui <app> --target android` runs these steps:

- It builds the app for the ABI of the device that `--device` names, the only one connected or else the emulator that it starts without a window, as [the GPU tests of Android](#the-gpu-tests) do.
- It builds the runner of `engine/tests/ui/android` with the pinned Gradle into `build/engine/android-ui-tests`, with the Kotlin tests of the app and the identifier of the app in its manifest, as a test APK that instruments itself, so it runs in a process of its own and drives the app from outside.
- It installs the app and the test APK, runs `am instrument`, which prints each test and each failure, and fails unless every test passed. The run must start its first test within a bounded time.
- A test that turns the device calls `turnDevice(rotation)`. An app that follows the sensor, as an app whose `orientation` is `landscape` does with both sides of landscape, turns only with the device and never with the rotation that UI Automator sets, so the test asks the run in a status of the report of the instrumentation, `haylenTurn=<rotation>`, and the run sets the accelerometer of the emulator through its console with `adb emu sensor set acceleration`, the way the device would read gravity in that rotation. The test then waits until the display takes the rotation. The run reads the accelerometer before the tests and gives it back that reading afterwards. A physical device turns only in the hands of a person, so a test that turns the device skips there with a sentence that says it needs the emulator, and a run on Device Farm stays green.
- Each test starts from the home screen, which also closes a notification shade that a test before left open. The settings that the run changes, the confirmation of immersive mode and `show_ime_with_hard_keyboard`, which shows the keyboard of the system while a hardware keyboard is attached, as the setting `Use on-screen keyboard` does, get back the values they had, an empty one included. The run never changes Do Not Disturb, which belongs to the person, so a test that taps a notification while Do Not Disturb hides them from the shade fails with that reason.
- When a test fails, it keeps the log of the device as `logcat.txt` next to the screenshots in `ui-tests/android` of the build folder of the app, where the failed test also left a picture of the window of the app as it failed, `failed-<test>.png`.
- It copies the screenshots back, uninstalls the app and the test APK, and shuts the emulator down when it started it.

The class `HaylenUiTestCase` starts the app again for each test, with the launch arguments of its class in the extra `dev.haylen.arguments` of the launch intent, and gives the tests these helpers:

| Helper | What it does |
| --- | --- |
| `launchArguments` | The launch arguments of the app, which a test class overrides, empty by default. |
| `revokedPermissions` | The runtime permissions, such as `android.permission.CAMERA`, that the app loses before it starts, so their dialogs show again whatever a test before answered. |
| `element(label)`, `element(pattern)`, `elementStartingWith(prefix)` | The node whose content description or text is the text, matches the regular expression or starts with the text, or the text field whose hint, its label, does. |
| `waitFor(...)`, `waitForStart(prefix)`, `tap(label)`, `tapButton(label)` | Waits until a node shows, and taps the node with the text, or the native button with the text, which the theme of Android may show in capitals. |
| `labelOf(node)` | Reads the content description of a node, or the text of a native view, and gives nothing once its element left the accessibility tree of the app after the search, so a test that waits searches again. A node keeps describing its element while other elements come and go, as the node of a view does. |
| `poll(timeout) { }`, `waitUntil(message) { }` | Checks a condition four times a second until it holds, and returns whether it held or fails with the message. |
| `answerPermission(button)` | Taps a button of the permission dialog of the system by its resource id, such as `permission_allow_foreground_only_button`, `permission_allow_button` or `permission_deny_button`, which hold in every language. A test names every id of an answer, since Android 10 offers the camera and the microphone with `permission_allow_button` where later versions offer them while the app is in use. It scrolls the dialog toward the button, which a phone held in landscape shows below the part that scrolls, and taps it once the window of the dialog has the input focus, since the dialog shows its buttons before its window takes input and a tap meanwhile reaches the activity under it, which drops it. |
| `permissionControl(id)` | The control of the permission controller with one of the resource ids, in a dialog or on a page of the settings of a permission, such as `allow_always_radio_button`. |
| `isKeyboardShown()`, `waitForKeyboard()` | Tells whether the keyboard of the system shows, or waits until it does, so the keys that a test types reach the field that edits. The input method service of the system tells it with the `mInputShown` of `dumpsys input_method`, which every version of Android from Android 8.1 prints, since the window of the keyboard leaves the windows that accessibility services read and the tree of its nodes reads as empty for a moment while the system turns the keyboard with the device, so only the service tells a keyboard that turns from a keyboard that closed. The report is no public API of Android, so a version that prints no `mInputShown` fails the test with a sentence that names its API level. Android shows no keyboard of the system while a hardware keyboard is attached, which an emulator reports for the keyboard of its machine, so the run turns on the setting `show_ime_with_hard_keyboard` that shows it anyway. |
| `tapNotification(text)` | Opens the notification shade, taps the notification with the text and waits until the app is in front. |
| `waitForNotification(text)` | Waits until the notification with the text is in the notification shade and closes the shade, such as before a test ends the app, since the alarm that posts a notification wakes the process of the app. |
| `goHome()`, `removeFromRecents()` | Sends the app to the background, or removes its task from the recent apps with `am stack remove`, which the system does when a person swipes the card away, whatever the launcher draws, and ends the process with `am kill` once it holds no activity, as the system does when it needs the memory, while the alarms and notifications of the app stay. |
| `simulateLocation(latitude, longitude)` | Reports a place through test providers of the GPS and the network until the test ends, which the operation `android:mock_location` lets the runner add on an emulator and on a device. |
| `isEmulator()` | Whether the tests run on the emulator, which lacks hardware such as a microphone that hears a room. |
| `turnDevice(rotation)` | Turns the emulator until the display takes the rotation, a quarter turn from `0` to `3` from the natural orientation of the device, and skips the test with the reason on a physical device. |
| `saveScreenshot(name)` | Saves a picture of the window of the app, never the whole screen, in `ui-tests/android` of the build folder of the app. |

### Windows

The command `haylen test --ui <app> --target windows` runs on a Windows machine and takes these steps:

- It builds the app for the processor of the machine through the desktop backend and verifies it.
- It runs pytest on the Python tests of the folder `ui-tests/windows` of the app, with the settings of `engine/tests/ui/windows/pytest.ini`, so every file `test_*.py` and every class whose name ends with `Tests` runs, and `--ui-test` picks classes by name. The tests import `HaylenUiTestCase` from `engine/tests/ui/windows`, and the variables `HAYLEN_UI_APP` and `HAYLEN_UI_OUTPUT` name the executable of the app and the folder of the screenshots, `ui-tests/windows` of the build folder of the app.
- Each test starts the app with the launch arguments of its class after `--` and ends it afterwards. Windows lets an app that the tests start come in front of the desktop only after input of the person, so a test clicks the app before it types, as a person does. It finds the elements of the app through UI Automation, the accessibility tree that the engine gives the screen readers of Windows, with the package `comtypes`, which `uv.lock` pins for Windows. It clicks and types with `SendInput`, which reaches the window in front of the desktop of the person who is signed in, so the desktop must be unlocked and run nothing else meanwhile. A machine of the cloud signs a person in on its own console for the tests, as [hardware testing](hardware-testing.md#ui-tests-of-windows) describes.

The class `HaylenUiTestCase` of Windows gives the tests these helpers:

| Helper | What it does |
| --- | --- |
| `launch_arguments` | The launch arguments of the app, which a test class sets, empty by default. |
| `element(name)`, `wait_for(name)` | The first element of the window of the app whose name is the text, or a wait until it shows, which fails with the names of every element of the window. |
| `click(name)` | Clicks the middle of the element with the name. The click fails the test with a sentence that names the window covering the element when another window of the desktop covers it, since the click would reach that window. |
| `wait_for_focus(name)`, `start_typing(name)` | Waits until the element with the name takes the keyboard focus, such as the field that a screen focuses a few frames after it shows, or clicks a field and waits until it takes the focus, so the keys that follow reach it. |
| `press(key, *modifiers)`, `type_keys(text)` | Presses a virtual key once with modifier keys held around it, such as `press(ord("V"), VK_CONTROL)`, or types letters and digits with their keys. Each key fails the test with a sentence when the window of the app is not in front of the desktop, since the key would reach another window. |
| `hold_until(key, name)` | Holds a virtual key down until the app shows an element with the name, sending the key down again for each repeat at the rate of the keyboard settings, as a keyboard does, which Windows marks as a repeat, and lets it go. |
| `set_clipboard(text)` | Puts text on the clipboard of Windows. |
| `use_keyboard_layout(layout)`, `restore_keyboard_layout(previous)` | Switches the input of the window of the app to a keyboard layout or input method, such as `00000411` for the Microsoft Japanese IME, which the language of the machine must hold, and back. Windows hands a new app the input method that the person used last, so a test that types starts from the layout it needs. |
| `save_screenshot(name)` | Saves a picture of the window of the app, never the whole screen, in `ui-tests/windows` of the build folder of the app. |

### The tests of the test project

The test project checks with them that a tap opens a category, that the software keyboard types, deletes and turns with a field on the iPhone and the iPad, that on Android each key types once, Backspace deletes, the keyboard stays open when the field is tapped again and comes back after it hid, the field keeps its text and its focus when the emulator turns to the other side of landscape, and a field asks the keyboard for no suggestions while the text area, which takes autocorrection, asks for corrections, as the input method service reports the input type of the field, that the keys that a UI test presses, which come from no keyboard of the hardware, reach the test "Keyboard" on the iPhone and the iPad and on the Mac as a macOS and as a Mac Catalyst app, that on the Mac, as a macOS and as a Mac Catalyst app, a click moves the editing to another field, each key types once, Backspace deletes, a held Backspace goes on deleting while it repeats, the Japanese input method composes kana, which the field holds as a composition until Return commits them, a paste replaces the selection and Tab moves to the next field, that on Windows the same happens with the keys of `SendInput` and the Microsoft Japanese IME, a link that starts a second process of the app reaches the app that runs as `linkOpened`, each repeat of a held Backspace deletes once also when the repeats come faster than the frames, and the error screen reads its title, its message and its buttons to UI Automation, that the keyboard of the Apple TV types into the search of its menu, and that on an iPad the framebuffer follows the window. That test tiles the window to the left half, resizes it there, tiles it to the right half and resizes it in Stage Manager. At each size it reads the framebuffer from the test "Window and device", compares it with the frame of the window times its scale, and checks that the controls of the window leave the button "Back" free. Tiny Island checks that its start plays from taps on the iPhone and the iPad, from clicks on the Mac as a macOS and as a Mac Catalyst app, and from the remote on the Apple TV, Car Dashboard and Smart Home turn to landscape and back to portrait and save a picture of each, and Music Streaming checks on an iPad mini in portrait that the texts of the mix of the day keep their width of 280 units and its illustration takes a line of its own.

On the iOS simulator, `StickFocusTests` opens `INP-015` and drives a gamepad of the app through the virtual controller of GameController, a `GCVirtualController` whose stick and south button the plugin `native-demo` draws over the app. The app reads it through `platform::AppleGamepads`, the code that reads every controller of iPhones, iPads and the Apple TV. The test pushes the stick up, down, left and right and up with a little sideways lean, and checks that each push moves the focus of the compass one step in its direction, and that the south button presses the focused button. tvOS has no `GCVirtualController`, which GameController offers only on iPhones and iPads, so on the Apple TV the remote and the engine tests of the focus with the stick, `FocusTest.MovesInEveryDirectionWithTheStick` and `RepeatsWithTheStickAsWithTheDirectionalPad`, cover it. The test also takes the virtual controller away and connects it again, which then takes the gamepad it had, and checks that a gamepad that the simulator connects of its own, such as an MFi controller named `Gamepad`, stays still while the virtual one acts, a check that it skips with the reason on a simulator without one. iOS lets an app connect one `GCVirtualController` at a time, so the engine tests with four virtual controllers of SDL check several gamepads at once.

The tests of plugins open their test with `--test <code>` and read its checks, which the results of a test show as cards whose accessibility label is the line of the check, such as `Pass: The text came back through the plugin it depends on.`:

| Test | iOS and iPadOS | Apple TV | Android |
| --- | --- | --- | --- |
| PLG-008, PLG-009, PLG-019 | The native screen that covers the app and closes, the screen of the plugin that answers the call, a cancel, a restart under the screen and the screen of SwiftUI, and the purchases of the fake store with a cancel and a restore. | The same, with the remote. | The same, but the screen of SwiftUI, which Android lacks. |
| PLG-024 | The text that the native part of the plugin of the test wrote through the native part of the plugin it depends on. | The same, with the remote. | The same. |
| PLG-023 | The frames that Swift fills in data views, which a texture of the app reads in place, and the view of the app that Swift sums and marks, whose mark the app reads back from the same memory. | The same. | The same, with Kotlin. |
| PLG-025 | The prompt of notifications and the tap on a notification while the app shows, from the Home Screen and after the system ended the app. | The test does not run there. | The same with the permission dialog, and the tap on a notification after the app left the recent apps. |
| PLG-016 | The prompts of the camera and the microphone, the cameras, a photo and the microphone with its level, on a device, since the simulator has no camera. | The test does not run there. | The same, on the emulator and on a device. |
| PLG-017 | The prompt of the location, the place that the test simulates and the native map. | The same, with the remote. | The same, with test providers of the location. |
| PLG-015 | | | The back button, which leaves the test for its list. |

The samples of the plugins of system capabilities keep UI tests of the same kind for every call of their plugin, as the repository of the plugins describes.

## Sanitizers

```sh
haylen test --sanitizers address
haylen test --sanitizers thread
```

The option `--sanitizers` builds the tests with sanitizers in a tree of its own, `build/engine/<host>-<config>-address` or `build/engine/<host>-<config>-thread`, so switching never builds the plain tree again. It sets `HAYLEN_SANITIZERS`, whose configuration stops with a sentence under MSVC, which has neither ThreadSanitizer nor UndefinedBehaviorSanitizer.

| Value | Sanitizers | What they instrument |
| --- | --- | --- |
| `address` | AddressSanitizer and UndefinedBehaviorSanitizer | The engine libraries, the tests and the other targets of the engine, which catch memory errors and undefined behavior in the code of the engine. AddressSanitizer also checks the libraries that the engine compiles from the sources of the dependencies it hands the bytes of apps: NanoSVG, HarfBuzz, SheenBidi, libunibreak, Monocypher and miniaudio, and the C++ of Varn, whose containers of the standard library the engine shares, since a container marks the room it leaves unused only in the code that AddressSanitizer instruments. |
| `thread` | ThreadSanitizer | Every C and C++ target of the build, dependencies included, because ThreadSanitizer sees only the synchronization of the code it instruments, such as the atomics with which libuv wakes its event loop. OpenSSL builds with its own scripts and stays uninstrumented. |

AddressSanitizer and ThreadSanitizer fail the test whose process raised a report. UndefinedBehaviorSanitizer prints its reports and lets the test go on. ThreadSanitizer runs the tests several times slower, and `TSAN_OPTIONS`, such as `TSAN_OPTIONS=halt_on_error=1`, tunes it. ThreadSanitizer cannot follow the `_longjmp` with which a yield of Lua jumps back, so those builds tell Varn to keep the yields of Lua as exceptions.

## The check of GCC

```sh
haylen test --compiler gcc
```

The builds of the engine on macOS and Linux compile with Clang, the Clang of Xcode on the Mac and the [one toolchain of Linux](build.md#the-toolchain-of-linux), while GCC, whose warnings differ, compiles it only in this check, which the job `gcc` of the full matrix of continuous integration runs too. GCC refuses a local that hides a member that a class inherits, such as a variable of the body of a test with the name of a member of its fixture, and a designated initializer that leaves out a member without a default initializer, which clang both allows. So a gate on Linux also compiles the engine with GCC, through the option `--compiler` of `haylen test`, which takes `--config` alone and runs no test. Code is checked on a machine of its own platform, so the option runs on a Linux machine alone and stops with a sentence on macOS and Windows.

The check configures `build/engine/linux-<config>-gcc` with the GCC of the machine, warnings as errors and the file and line of each instruction as its debug information, as the Debug trees of continuous integration do. It compiles every source of every target, the test programs, the GPU tests, the benchmarks, the tools and the player with the runtime of Linux among them, with the files that the build generates for them, and links nothing, since a warning comes from a compile while the links of the programs would take most of the time. The build goes on after a failure, so one check reports every warning of a change, and the tree stays, so a later check compiles only what changed. Before each check, CMake runs again in a tree whose CMake files changed, as a build of the tree does, so the check takes the sources that the current CMake files name.

The times of the check with four jobs on an arm64 Linux machine of sixteen cores:

| Check | Time |
| --- | --- |
| The first check, which configures the tree and compiles the dependencies | 1124 s |
| A check without a change | Under a second |
| A check after a change of one source of the engine | 13 s |
| A check after a change of `haylen/core/Log.hpp`, a header that most sources read | 102 s |

## Fuzzing

```sh
haylen engine fuzz
haylen engine fuzz --seconds 600 --llvm /opt/homebrew/opt/llvm/bin
```

A fuzzer feeds a parser with inputs that libFuzzer generates, to find the inputs that crash it. The command `engine fuzz` builds the fuzzers of the parsers that read untrusted bytes and runs each one for a while.

| Option | Default | Meaning |
| --- | --- | --- |
| `--seconds` | `60` | How long each fuzzer runs. |
| `--llvm` | the variable `HAYLEN_LLVM`, or else the LLVM of a package manager | The `bin` folder of an LLVM whose Clang links libFuzzer. Without either, the command looks in `/opt/homebrew/opt/llvm/bin`, `/usr/local/opt/llvm/bin` and `/usr/lib/llvm-<version>/bin` of every version that the packages installed, the newest first. Apple Clang does not ship libFuzzer. |
| `--jobs` | the processors minus one | The parallel jobs of the build. |

The command configures `build/engine/fuzz` in the Debug configuration with that Clang and `HAYLEN_BUILD_FUZZERS`, which instruments every target for libFuzzer and AddressSanitizer. It builds the thirteen fuzzers and runs each on inputs of at most 64 KiB. Each fuzzer has a corpus of its own in `build/engine/fuzz/corpus/<fuzzer>`, which keeps the inputs that reached new code for the next run. A crash stops the command with the input that caused it.

| Fuzzer | What it checks | Tests that drive the same code on every run |
| --- | --- | --- |
| `haylen-bitmap-font-fuzzer` | It reads each input as a BMFont file of `text::BitmapFont`, in the binary format when its first byte is odd, which puts the magic of that format before the rest, and in the text format otherwise, and lays out text with what reads. The parser may reject a file only as data that is not a BMFont file. | `BitmapFontTest`, with cut files, unknown blocks, blocks shorter than their fields, huge page counts and pages past 16 bits. |
| `haylen-content-fuzzer` | The parsers of the content formats treat every file as hostile. The first byte of an input picks the chunk record, the shard header, the shard index, the catalog, the manifest or the channel descriptor, and the parser may reject the rest only with a content error. | The hostile input tests in `engine/lua/tests/content/HostileInputTests.cpp`, with random bytes and damaged copies of valid files. |
| `haylen-font-fuzzer` | It reads each input as a TrueType or OpenType font file, or as the first faces of a collection, the two ways the engine draws fonts: it lays out text in several scripts through the distance field atlas of `text::TrueTypeFont`, and it draws the same characters at two sizes through the font loader of Dear ImGui. A file may fail only as data that is not a font, or with a glyph or an atlas too large for the device. | `FontFileTest` and `BackendTest`, with glyphs made of themselves, outlines past the end of their table, character maps that count more segments than they hold, truncated advances and an em square of no units. |
| `haylen-gltf-fuzzer` | It reads an input that starts like a GLB file or a JSON object as a whole glTF file, starting from the glTF test files of `engine/tests/data/gltf/content/`, which seed its corpus. Any other input gives its first byte to pick a document whose shape is fixed and its other bytes to that document: as the binary chunk of a skinned, animated and morphed triangle, so the rules of the data and the reading of accessors run on hostile bytes, or as the text of the `data:` URIs of a buffer and an image. A document that reads has every accessor read, every image decoded within 64 pixels and every animation made into a clip of `haylen::animation3d` that samples at times across it and past its ends, every skin made into a skeleton and a skin whose palette bends the vertices of each primitive it bends with 4 and 8 influences, the morph targets of every primitive blended at half their weights, and the physics of its extensions added to a world of 64 bodies and taken out again. The reader may refuse an input only with its failure of a glTF file, the physics only with the sentence of what a world refuses or with a world that is full, a decode only as data that is not an image, a sample only as a rotation that its spline passes through zero and a dual quaternion palette only for a joint whose inverse bind matrix scales an axis to zero, so a valid document that makes no clip, skin or morph targets is a bug it reports. | `ReaderRulesTest`, with a rule of each kind that the reader checks broken in a valid triangle, the broken files of the test data, `ClipTest`, with hostile animations of documents made in code, `SkeletonTest` and `MorphTargetsTest`, with hostile skeletons, weights and targets, and `PhysicsGltf3DTest`, with the physics of the test file broken one part at a time. |
| `haylen-image-fuzzer` | It decodes each input with `graphics::Image::decode` as a PNG, JPEG, GIF, BMP, WebP or TGA file, which its first byte picks by putting the signature of that format before the rest, and bleeds and halves what decodes. The decode may fail only as data that is not an image of at most 1024 pixels on a side. | The image tests in `engine/tests/graphics/GraphicsTests.cpp`, with a header that declares a side too long and data that inflates past its image, and `WebpImageTest`, with lossless, lossy and translucent WebP files, a canvas too wide, an animated file, an AVIF file and cut data. |
| `haylen-input-fuzzer` | The reader of input recordings may reject an input only as a malformed recording. | `InputRecordingTest`, with truncated, trailing and oversized inputs. |
| `haylen-navmesh-fuzzer` | It reads each input as a `.navmesh` file with `navigation3d::NavMesh::decode`, either as it is or flipped into the bits of a room that it baked once, with obstacles or without, which an input picks by its first bytes, and asks what reads for a path, a ray, random points and its triangles. The reader may refuse a file only as one that is damaged or was not made by this version of Haylen. | `NavMesh3DTest`, with every cut of a file, hundreds of flipped bits and the inputs of the fuzzer that leave more edges around a corner of an obstacle layer than the removal of that corner kept, leave a hole of fewer than three corners where a corner was removed, or turn its voxels into polygons that a ray walks through without end. |
| `haylen-ogg-fuzzer` | It reads each input as an Ogg file with the page index of streamed Ogg Vorbis sounds: it checks the first packet, reads the length, records the pages as decoding in order does and searches for frames in a new index, which bisects the file. Every page it finds must start inside the file and end at or before the frame. | `OggPageIndexTest`, with cut files, headers that claim the largest pages, copies of headers inside pages and runs of capture patterns. |
| `haylen-physics-query-fuzzer` | It turns each input into a query of a 3D world of the Jolt backend that holds a body of every kind of shape, by its first byte: a ray cast, a ray cast of any hit or of every hit, a shape cast, a shape cast of every hit, the overlaps of a shape, a sphere or a box, with the floats that follow as its points, directions, lengths, rotations and motions. The query may fail only with the sentence of a value that no query takes. | `PhysicsQuery3DTest`, with values that are not numbers, directions without length, shapes without volume, rotations of zero and empty boxes. |
| `haylen-physics-shape-fuzzer` | It turns each input into the data of a 3D physics shape of the Jolt backend, by its first byte: the points of a convex hull, the positions and indices of a triangle mesh, or the heights of a heightfield on a grid that they fill or on a side that the input names. Building the shape may fail only with the sentence of data that makes no shape. | `CollisionShape3DTest`, with points on one plane, indices past the last vertex, triangles without area, heights that do not fill the grid and holes past the last sample. |
| `haylen-messagepack-fuzzer` | It decodes each input with `core::MessagePack` and encodes the result again, which may fail only as bytes that are not valid MessagePack. | `MessagePackTest`, with truncated, trailing, deeply nested and oversized messages. |
| `haylen-placeholder-fuzzer` | It decodes each input as an image placeholder of `graphics::ImagePlaceholder`, which may fail only as a text that is not a placeholder. | `ImagePlaceholderTest`, with empty, cut, padded, foreign and oversized texts. |
| `haylen-vector-image-fuzzer` | It reads each input as an SVG document with `graphics::VectorImage::parse` and rasterizes what reads at 64 pixels on its longest side, which may fail only as a text that is not an SVG document with a size. | `VectorImageTest`, with documents without a size and rasters too large. |

## Coverage

```sh
haylen engine coverage
haylen engine coverage --jobs 4 --sanitizers address
```

Coverage uses the source-based coverage of LLVM, so it needs Clang. The command `engine coverage` works in these steps:

1. It configures `build/engine/coverage` in the Debug configuration with `HAYLEN_ENABLE_COVERAGE=ON` and without the player.
2. It builds `haylen-tests` and `haylen-lua-tests` and runs every test of both, which writes one profile per process into `build/engine/coverage/coverage/`.
3. It merges the profiles with `llvm-profdata`, prints the report of `llvm-cov` over both programs, which sums what each one covers, and writes an HTML report to `build/engine/coverage/coverage/html/index.html`.

The report leaves out the dependencies, the tests themselves, generated files and the platform folders in `engine/src/platform/` that need the SDK of a platform: `apple`, `android`, `web`, `windows` and `linux`. On macOS the LLVM tools come from Xcode through `xcrun`, and elsewhere they must be on `PATH`. The command also takes `--sanitizers`, which measures with sanitizers too. Coverage of the engine stays as close to 100 percent as the code allows.

## Formatting

```sh
haylen engine format
haylen engine format --check
```

The command `engine format` runs `clang-format --style=file` on every `.h`, `.hpp`, `.c`, `.cpp`, `.m` and `.mm` file under `engine/include`, `engine/src`, `engine/tests`, `engine/tools`, `samples`, `templates` and `tools/haylen`, whose backend templates hold sources too. It skips build outputs inside those folders, such as the `.cxx`, `.gradle`, `build` and `_deps` folders. It also skips the files of the plugin template whose names hold a token such as `{{NAME}}`, which become code only once `plugin new` replaces their tokens. The test `PluginScaffoldTest` of the tooling creates a plugin from the template in a temporary folder and checks the format of its C and C++ code with `clang-format` and the lambda markers, so the template keeps the rules of the code it becomes.

Then it lists every multi-line lambda, and every raw string of the tests that spans lines, such as a Lua or JSON source, outside a `// clang-format off` and `// clang-format on` region, because `clang-format` cannot lay them out well. Last, it formats every Python file of the repository with `ruff format` and checks it with `ruff check`, with the rules of `pyproject.toml`, which ignore none of the rules they select. The option `--check` changes nothing. It fails when a file is not formatted, a lambda lacks its markers or Ruff finds a problem. The command `clang-format` must be on `PATH`, and continuous integration installs version 23.1.3 with `pip install clang-format==23.1.3`. Ruff comes with the development group of the tooling, so uv brings it.

## The tests of the tooling

```sh
uv run pytest
uv run pytest tools/tests/platforms/android
uv run pytest tools/tests/repository -k docs
```

The tooling has its own tests, written for pytest, which uv runs with the locked development group of `pyproject.toml`. They need no build, so they run in seconds on every machine. Each test file holds one class named after its subject with a `Test` suffix, such as `BackendRegistryTest`, whose methods name the behavior they check.

| Path | What it tests |
| --- | --- |
| `tools/tests/test_*.py` | The core: the manifests `haylen.json` and `plugin.json`, the resolution of an app into the project of a target, the registry of backends and engine ports, the commands through the parser of the command line, the processes and the terminal of the tooling, the shaders of apps, the static linking of targets, the plugins of the repository and the keys of `haylen.json` that the engine reads. |
| `tools/tests/platforms/<backend>/` | Each backend and engine port: the projects it generates from fixed inputs, which the same inputs generate again without a change, how it merges the contributions of plugins, its verification and the commands it would run, which `RecordedCommands` records instead of running. |
| `tools/tests/plugins/` | The plugins of an app as `plugin add`, `plugin update`, `plugin remove` and `plugin list` change and show them, and as builds find them: copies and folders, and git repositories that the tests commit to, with the pins of `haylen.lock`, the refusal of a Release build without a pin and of a `path` that leads outside its repository. |
| `tools/tests/development/` | The development server, the package server, the debug relay, the console line, the keys of a run, the runs and captures of apps, the WebSocket connection and the site server. |
| `tools/tests/content/` | Protected releases, key folders, release inspections and Steam depots, with a content tool that records its calls. |
| `tools/tests/engine/` | The command `test`, the engine trees, the GPU and UI tests, the headless browser, coverage, LLVM, the consumer project, `engine clean`, Emscripten, the shader compiler and the checks of the web, with their commands recorded. |
| `tools/tests/extensions/` | [The proof of an external port](../platform/ports.md#the-proof-of-an-external-port), which runs only with `uv run pytest -m port`. |
| `tools/tests/data/` | The app and the backend of the test port that the proof of an external port installs. |
| `tools/tests/repository/` | The rules of the repository, which the next list describes. |
| `tools/tests/support/` | The shared doubles: `FakeBackend` and `FakePort`, a backend and an engine port of the platform `fake`, `ToolingFixture`, which makes apps, plugins, SDK manifests and a registry in a temporary folder, `RecordedCommands`, a context whose native tools never run, `ManualClock`, a clock that only the test moves, which the checks that bound their waits take instead of the real time, and the readers of tracked files and Markdown pages. |

The test `test_architecture.py` checks the rules that the design of the tooling depends on:

- The core layers, `haylen.core`, `haylen.plugins`, `haylen.sdk`, `haylen.native` and the contract modules directly in `haylen.platforms`, never import a concrete backend from `haylen.platforms.<name>`.
- The imports of the package form no cycle.
- Every Python file of the repository, the scripts of the samples and the actions of CI included, holds its docstring, its imports, one top-level class and, for a script that runs, the `__main__` guard that calls the static `main` of that class, with no free functions, no module-level variables and no function inside a function. Every `__init__.py` is empty, and no file uses `TYPE_CHECKING` or `from __future__`.
- No Python file outside the tests raises a built-in exception, since expected failures are the typed errors of `haylen.core.errors`, apart from the `SystemExit` with which the command line ends. The doubles of the tests raise the failures of the system and the defects of the parts that they stand in for.

The rules of the repository need no build either. The tests of `tools/tests/repository` check:

- That every tracked file and folder uses dashes where nothing requires an underscore, and so does every target, project and install component of the CMake files.
- That only the SDL platform layer reaches SDL, that only the GPU devices include the headers of their graphics APIs, that no Lua binding knows a host, that the portable code of the engine names no system, and that only Windows and Linux start the text input of SDL.
- That every test source of `engine/tests` and `engine/lua/tests` is named by a CMake list, so no test file passes by never building, through `TestSourceTest`.
- That the test port reaches the engine only through its public headers, and that the tooling names only the capabilities of the contract of ports.
- That comments of every language and the texts of the interface are written as the project asks, that the Python of the repository reads and writes every text as UTF-8, that the launchers run the tooling through uv, that every name a Python file takes from a module of the repository exists there, that Ruff ignores no rule and no Python file turns one off, that the format check finds the lambdas and the raw strings of the tests without their markers, and that the package of the tooling carries the version of the engine.
- That the animated sheets and the images of the samples hold their pivots and have clean edges.
- That no tracked file records the history of the repository, such as a rename, an earlier name or a change, through `NoHistoryTest`.
- That the sources sit where a reader looks for them, through `SourceLayoutTest`: the source of a public header mirrors its folder, the engine names no folder of the samples or the templates, apps include only the public headers of the engine and a macro only configures a dependency.
- That the repository holds only what belongs in it, through `RepositoryFilesTest`: a license next to every font, the sibling repositories named only where they are described, no private or temporary file, layers of the app scaffolds that share no file and scaffolds with the format settings of the repository.
- That every package of CPM carries its hash, that nlohmann/json resolves before Varn, that every patch is documented and keys its package, and that no sample, template or plugin brings code of a third party, through `DependenciesTest`.
- That the board of `KANBAN.md` agrees with its records, through `KanbanTest`, that every function of the Lua layer that yields has a test that yields through it, through `LuaYieldTest`, that no file but the `pyproject.toml` of each Python package copies the version and that every package builds with the build backend of the tooling, through `VersionTest`, and that every class of pytest tests takes the suffix that pytest discovers.
- That the [commands page](../reference/commands.md) has a section for every command of the command line that names each of its options, and that the paragraph of the command line in `AGENTS.md` names every command, through `CommandDocsTest`.
- The documentation, through `DocsTest`: the titles, the languages of code blocks, one line per paragraph, every relative link and its heading, the tables of the indexes, that every row of a table has as many cells as its header, and that no long sentence repeats in another page.

### The proof of the extension points

The tooling proves that a platform joins it without a change of the core. The registry finds `FakeBackend` and `FakePort` through the same entry points as the backends of the repository, and the tests of `BackendRegistryTest` and the resolver check that a port and a backend match by their system, environment, toolchain, binary interfaces and capabilities, even with different target names, that a port without the capabilities of a backend does not match, that an extension of another contract version stops every command that needs it, and that two extensions of one target refuse to load. The engine side of the same proof is [the test port](#the-test-port), which builds and plays an app on a platform and a GPU device that come from outside the engine. The test `tools/tests/extensions/test_external_port.py` joins both halves: it installs an engine port and a backend from outside the repository into an environment of their own and builds, verifies and runs an app with them, as [the proof of an external port](../platform/ports.md#the-proof-of-an-external-port) describes. It builds the engine, so it runs only with `uv run pytest -m port`.

## Continuous integration

The workflow `.github/workflows/ci.yml` runs in two ways, and one condition on each job says which it belongs to. Every push to a branch and every pull request runs the small set, which answers in about 10 to 15 minutes: the `format` job, with the format and the tests of the tooling, and the `tests` job on Linux and macOS, with the engine tests. A run started by hand, with `gh workflow run ci.yml --ref main`, runs the full matrix: every SDK and slice, every platform job, the GPU tests, the sanitizers, the test project, the fuzzers and the checks of releases. The full matrix runs at the end of each block of work, and its failures are fixed together afterwards. A change that touches only Markdown files, `docs/` or `extras/` starts no run, since the tests of the tooling check the docs on every machine before a commit. A newer push to the same branch or pull request cancels the run in progress, so only the run of the newest commit goes on, while a run started by hand has a concurrency group of its own, so no push cancels it and it cancels nothing. The workflow only tests, so no job publishes anything, and tags and releases start no run. A GitHub release of the repository is its source archive alone, since every developer builds the SDKs of their apps with `haylen sdk build` on their own machine.

The full matrix builds exactly what the SDKs and the apps that developers ship hold: every slice and architecture that `sdk build` and the app builds make by default, such as the device and simulator slices of iOS, tvOS and visionOS, the slices of macOS and Mac Catalyst with the architectures they ship and the three ABIs of Android. It runs tests only on the common platforms: Linux, Windows, macOS on Apple silicon, Android through its emulator and the web, and it checks iOS by building apps for its simulator, so no job tests an Intel Mac. No job repeats what another job proves. The macOS builds of a run started by hand, the Apple slices, the macOS SDK and the macOS tests, run on a Mac of the project while the repository variable `HAYLEN_MAC_RUNNER` names the label of its self-hosted runner, and on the image `xcode-27` of GitHub without it, while the push runs and the jobs that open windows or simulators always run on that image, so a pull request from a fork never reaches the Mac and a run never waits for a Mac that is gone. That Mac brings its own Python 3.15 on the `PATH` of its runners, since the action `setup-python`, which runs only on hosted runners, installs Python with `sudo`, and every pull request from someone outside the organization waits for the approval of a maintainer before any job of it runs. Every job and step has a short name that is a fixed string, and a job of a matrix shows its values after its name, such as `Sanitizers (address, 1/3)`, so a skipped job never shows an expression.

Every job runs the command `haylen` through uv with `--verbose`, and every build passes `--jobs` with all the processors of the runner. The variable `LINUX_PACKAGES` of the workflow lists the development packages that the engine builds against on Linux: Ninja, the X11, Wayland and input libraries that SDL compiles against and loads when the app starts, and the headers of EGL and OpenGL. The variable `MESA_PACKAGES` lists Mesa lavapipe for Vulkan with its validation layers and Mesa llvmpipe for OpenGL, which draw the GPU tests of Linux, and Xvfb, the X server without a screen that the GPU tests of Linux run under. The workflow sets the variable `HAYLEN_WARNINGS_AS_ERRORS`, so a compiler warning in a target of the engine fails the build on every platform, as the [CMake options](build.md#cmake-options) describe.

### The compiler cache

Every compile of every job goes through sccache, which keeps the objects under the prefix `sccache/` of the Cloudflare R2 bucket `haylen-ci` and reaches it through the S3 API of R2. The workflow hands sccache the bucket, the region `auto` and three secrets of the repository: `HAYLEN_R2_ENDPOINT`, the address of the S3 API of the account, and `HAYLEN_R2_KEY_ID` and `HAYLEN_R2_SECRET`, the token that reads and writes that bucket alone. Every run of a push or of a branch of the repository reads and writes the cache, so the first job that compiles an object stores it and every later job, in the same run or another, downloads it. A pull request from a fork gets no secrets, so its jobs compile without the cache, and nothing else differs for them. The bucket deletes an object 30 days after it was stored, so the cache never needs cleaning.

The action `.github/actions/build-environment`, which every job that builds starts with, installs the release of sccache that its input `sccache-version` names, from the tools of the bucket, and points the variables `CMAKE_<LANG>_COMPILER_LAUNCHER` of C, C++, Objective-C and Objective-C++ at it, as the [build guide](build.md#settings-of-every-build) describes. So every compiler that CI uses compiles through it: Clang on macOS and Linux, MSVC on Windows, the Clang of the Android NDK, also inside the builds of Gradle, the toolchains of Xcode for every Apple slice, and Emscripten. The server of sccache lives for the whole job, since `SCCACHE_IDLE_TIMEOUT` is `0`.

The cache cannot hide a failure. sccache finds an object by the hash of the compiler, its options and the preprocessed source, so a change to any source, header or option compiles the source again, and every link, test and check runs on every run. A precompiled header would break that hash, since sccache with GCC leaves what the header defines out of it, so no target of the build compiles with one, SDL included, whose own precompiled header the engine turns off. Release builds compile their objects with link-time optimization, which sccache caches as it caches any object, while the link that optimizes the whole program runs every time. MSVC writes the debug information of Debug and Release builds into each object, which sccache needs, as the build guide describes. The compiler of Emscripten is a script that stays the same from one version to the next, so a job that compiles with Emscripten puts the version of Emscripten that `tools/haylen/toolchains/emscripten.py` pins into the hash of every object through the variable `SCCACHE_C_CUSTOM_CACHE_BUSTER`, and a new pin compiles everything again. The workflow sets `HAYLEN_DEBUG_INFO` to `LINES`, as the [build guide](build.md#cmake-options) describes, so the Debug objects keep only the file and line of each instruction, which stack traces and sanitizer reports read, and stay small to move, while the Release objects keep them on every run, as every Release build of the engine does.

sccache hashes the program of the compiler that it runs, so the hash of every object follows that program. On macOS, CMake finds `/usr/bin/cc` and `/usr/bin/c++`, launchers of the system that run the clang of the selected Xcode with the SDK of macOS, and those launchers change with each version of macOS. GitHub moves its runners to a newer image over days, so jobs of one run land on images of different versions of macOS with the same Xcode. So the action `build-environment` names the clang of the selected Xcode in `CC`, `CXX`, `OBJC` and `OBJCXX`, and in `SDKROOT` the SDK of macOS that the launchers pick, and an object keeps its hash on every image with that Xcode. The images of Windows can differ in the version of MSVC itself, which is a real change of the compiler, so a Windows job on an image with another MSVC compiles the objects that this MSVC never compiled.

The workflow sets `SCCACHE_BASEDIRS` to the workspace of the job, so sccache hashes the options of every compile without the folder of the checkout, such as its include folders and its prefix maps. No compile definition of the build names a folder of the checkout, and the compiles map the folders of the machine to fixed names, as [paths in objects](build.md#paths-in-objects) describes, so every object of the engine and of its dependencies hashes the same, and holds the same bytes, on a machine that builds in another folder with its own base folder, such as the batch machines of [Hardware testing](hardware-testing.md). Only the probes that CMake compiles while it configures, in folders of random names, compile again in every tree.

### The caches of dependencies and tools

The bucket `haylen-ci` keeps one layer under each prefix, so each one can be listed, measured and expired on its own:

| Prefix | Layer |
| --- | --- |
| `sccache/` | The objects of the sources of Haylen and its dependencies that sccache compiled, which `SCCACHE_S3_KEY_PREFIX` names. |
| `dependencies/` | The sources of the dependencies that CPM downloads, the prebuilt packages of the dependencies that build with build systems of their own, and the Android dependencies that Gradle downloads. |
| `tools/` | The tools that the builds download: CPM, sccache, the shader compiler, XcodeGen, the SDK of Emscripten with its ports and Gradle. |

Every cache besides the objects of sccache is a Zstandard archive of tar, which the action `build-environment` restores with the AWS CLI of the runner and the token of the compiler cache. zstd decompresses the archive into a file of the temporary folder of the runner, which tar then reads, since the tar of macOS stops reading at the end marker of an archive, before the padding that follows it, and a pipe from zstd into tar would close while zstd still writes. A pull request from a fork, which gets no secrets, downloads and builds them itself. An archive of a few hundred megabytes moves in a few seconds each way. The built libraries and SDKs of Haylen and Varn never go into the bucket: every run builds them, and only their objects come from the compiler cache.

| Cache | Folder | Key |
| --- | --- | --- |
| The sources of the dependencies | One folder of `.cache/cpm`, which `CPM_SOURCE_CACHE` names, for each archive | The system and the identity that CPM gives the pin of the package, as [the sources of the dependencies](#the-sources-of-the-dependencies) describes. Every job saves the sources that its CMake trees used and the bucket lacks. |
| CPM | `.cache/cpm/cpm` | The hash of `engine/cmake/cpm.cmake`, which pins the version of CPM and the SHA-256 of its script, the same on every system, since `.gitattributes` checks `engine/cmake` out with the line endings of the repository everywhere. Every job that lacks it saves it. |
| The prebuilt packages of the dependencies | `.cache/packages`, which `VARN_PACKAGE_CACHE` names | The name of the job, its system and processor, the version of each compiler of the runner and the hash of the pins of the dependencies. The `android-sdk` and `android-gpu` jobs, which build with the Android NDK, add the hash of `tools/haylen/toolchains/android_ndk.py`, which holds its pin and its options, so no other job builds its packages again after a change of that file. Every job that builds the engine saves its own, since each one builds for its own targets. |
| The shader compiler | `.tools/haylen-shaderc-<commit>` | The system, the processor and the hash of `engine/cmake/haylen-shader-compiler.json` and of `engine/cmake/haylen-shader-compiler.cmake`. The `tests` job of each system saves it, and every other job reads it. |
| XcodeGen | `.tools/xcodegen-<version>` | The system, the processor and the hash of `tools/haylen/toolchains/xcodegen.py`, which pins its version and SHA-256. The `apple` job, which generates the Xcode project of an app, saves it. |
| Emscripten and its ports | `.tools/emsdk` and `.cache/emscripten/ports` | The system, the processor and the version that `tools/haylen/toolchains/emscripten.py` pins. The `web-sdk` job saves it on Linux and the `apple` job on macOS, and the `web` job reads it. The jobs that compile with Emscripten point `EM_CACHE` at `.cache/emscripten`, so the libraries that Emscripten builds stay out of the SDK and out of the cache, while the ports that it downloads land in `.cache/emscripten/ports`. |
| The Android dependencies of Gradle | `.cache/gradle/caches/modules-2`, under the folder `.cache/gradle` that `GRADLE_USER_HOME` names | The name of the job, its system and processor, and the hash of every `.gradle.kts` file and every `plugin.json` of the repository, which pin the Android Gradle plugin, Kotlin, AndroidX and the dependencies of the plugins, and of `tools/haylen/toolchains/gradle.py`. The `android-sdk`, `android` and `android-ui` jobs each save their own, since each one builds other projects. The archive holds the artifacts and the metadata that Gradle downloaded from the Maven repositories, so no job asks Maven Central or the Maven repository of Google for them, and Gradle never copies an artifact of a local repository there, such as the Android libraries of the engine SDK. |
| Gradle | `.tools/gradle-<version>` | The system, the processor and the hash of `tools/haylen/toolchains/gradle.py`, which pins its version and SHA-256. The `android-sdk` job saves it. |

The prebuilt packages are the dependencies that build with build systems of their own, which no compiler cache spares from building one source after the other. Varn builds OpenSSL with its own `make`, and with `VARN_PACKAGE_CACHE` set it keeps each build as a package of the headers and libraries in a folder named after the hash of everything the build depends on, as the [build guide of Varn](https://github.com/varn-org/varn/blob/main/docs/build.md) describes. A tree whose hash names a package takes it and builds no OpenSSL, so a run builds OpenSSL only after a change of the pins or of a compiler. The dependencies that CMake builds compile in the build of the engine itself, one object at a time from the compiler cache.

Each key ends with what its contents depend on, so a new pin or compiler makes its own copy and no cache hides a failure. The restore notes a key that the bucket does not hold yet, and the action `.github/actions/caches`, the last step of every job that builds, saves it once everything before it succeeded. A save only creates a key: it writes with the condition `If-None-Match: *`, so the bucket refuses the write once another job stored the key first, and no save ever replaces an object. A download that the build checks against the SHA-256 of its pin is saved by any run of the repository, a branch included: CPM, which CMake checks against the hash in `engine/cmake/cpm.cmake`, the sources of the dependencies, which CPM checks against the hash of each pin before it extracts them, and the tools whose download a pinned SHA-256 checks, sccache, the shader compiler, XcodeGen and Gradle. The key of each names its pin and the hash of its contents, and a branch only adds the keys that the bucket lacks, so no branch changes what the default branch or another pin takes, and a branch that pins a new dependency or tool downloads it in its first run alone, while the default branch takes that copy once the pin lands. Every job saves CPM and the sources that CPM downloaded in the job, while a tool is saved by the one job that the table names. A cache that a job builds, that holds many pins at once or whose download no pinned SHA-256 checks, the prebuilt packages, the Android dependencies of Gradle and the SDK of Emscripten, is saved only in the runs of the default branch. A pull request from a fork gets no secrets and saves nothing. An answer of the bucket other than a missing key or a refused write of a key that another job stored, such as a refused token, stops the job. The bucket deletes an object of any prefix 30 days after it was stored and an upload that never finished after a day, so the copies of earlier pins leave by themselves. Windows extracts no symbolic link whose target comes later in an archive, so the archives of Windows hold the files that the links of the sources name.

### The sources of the dependencies

CPM keeps each source that it downloads in a folder of its cache named after the pin of the package: the hash of its origin, the address and the SHA-256 of its archive, of which CPM takes the shortest start that no other source of the package uses and keeps the whole hash in a file next to the folder, or the key that the build gives a patched package, made of the SHA-256 of its archive and of the contents of its patches. CPM checks the SHA-256 of every archive that it downloads, so no source reaches the cache, or the bucket, without the hash of its pin. The script `.github/actions/caches/sources.py` keeps each of those folders in the bucket as one archive, `dependencies/sources/<system>/packages/<package>/origin-<hash>.tar.zst` or `dependencies/sources/<system>/packages/<package>/key-<key>.tar.zst`, so a new pin, a new patch or a new version of CPM names a source of its own and no source hides a failure.

CPM learns which sources a build needs only as it configures, Varn adds the sources it needs from its own pins, and a restore runs before the configure, so the bucket also keeps lists of the sources that the jobs used, `dependencies/sources/<system>/lists/<pins>/<digest>.txt`. The pins are the hash of `engine/cmake/cpm.cmake`, `engine/cmake/haylen-dependencies.cmake` and the patches, which is the same on every system, since `.gitattributes` checks `engine/cmake` out with the line endings of the repository on Windows too, and the digest is the hash of the list itself, so every job writes the list of what it used without a race. The action `build-environment` restores, side by side, every source that a list of the pins of the commit names, or of the newest pins of the system when the bucket holds no list of these, as a branch that changes a pin or the default branch right after it finds. It restores each folder with the name that CPM gives it, so CPM finds it as one that it downloaded, and the compiles of its files keep their hashes in the compiler cache. CPM then downloads only the sources that the bucket lacks, such as the one source of a new pin. The action `caches` reads, in every `CMakeCache.txt` of the workspace, the folder of each package that CPM added, saves each source that CPM downloaded in the job and the bucket lacks, never a source that the job restored, and saves the list of the job when the bucket lacks it, while a job whose trees used no source saves no list. The script reads each object of the bucket in one request with `aws s3api get-object`, since R2 refuses the ranged requests of `aws s3 cp` for an object of no bytes.

The log of each job tells where every source came from: the restore prints `Restored the source "harfbuzz/origin-<hash>"` for each source of the bucket and `The bucket holds no source` for each one that a list names and the bucket lost, and the save prints `The job downloaded the source` for each source that CPM downloaded from its origin, `Saved the source` for each one it uploads, and how many of the sources that the CMake trees used came from the bucket.

### What a job reports

Ninja names every compile it starts, such as `Building CXX object`, whether the object comes from the compiler cache or from the compiler, so a log full of compiles does not mean that the job compiled them. The action `.github/actions/compiler-cache`, the step `Report the compiler cache` at the end of every job that builds, prints how many compiles came from the cache, how many compiled because the cache held no object for them, how long reading the objects took, and why sccache could not cache the other calls, such as the checks of a configure step. The same report lands in the summary of the job.

### SDKs between jobs

The jobs of a run hand the SDKs that one of them built to the others through the action `.github/actions/sdk`, as an artifact of the run that nothing outside the run reads and that GitHub deletes after a day, so no SDK builds twice in a run. The `linux-sdk` and `windows-sdk` jobs hand over the desktop SDKs of Linux and Windows, with the player and the content tool, to the jobs that build apps, so no job waits for the SDK of another system. The `web-sdk` job hands over the web SDK to the `web` and `apple` jobs, the `android-sdk` job the Android SDK to the `android` job, and the `macos-sdk` job the desktop SDK of macOS to the `apple` job. The `apple-simulator-slices` and `apple-slices` jobs build the slices of `Haylen.xcframework` side by side, one slice each, with `sdk build --output build/slices/<slice>`, and the `apple` job joins them with `sdk join`, as the [commands](../reference/commands.md#sdk-join) describe. The `apple-ui` job joins only the slices of the iOS and tvOS simulators, and the `apple-mac-ui` job only those of macOS and Mac Catalyst.

### The browser of the pages

A `web` job whose checks fail keeps the logs of its failed pages, the folder `build/logs/web-checks`, as an artifact of the job that GitHub deletes after three days. An `apple-ui` or `apple-mac-ui` job whose UI tests fail keeps the folders of their failed runs in `build/engine/<platform>-ui-tests/results`, with the result bundles, the screenshots and the tree of the app at each failure, the samples of the app and the diagnostics of the simulator, and an `android-ui` job whose UI tests fail keeps their screenshots and the log of the emulator, each as an artifact of the job that GitHub deletes after three days.

The `web-sdk`, `web` and `apple` jobs open pages in the headless Chrome of the runner. A runner reads a program from its disk page by page the first time the program runs, and the first start of Chrome there reads about 150 MB in some 1,600 page faults. That start took from under a second to more than 30 seconds, while every start after it answers within a second. So each of these jobs runs the action `.github/actions/browser` right before its first page, which reads the whole browser in one pass of a few seconds. The tooling waits 30 seconds for a browser to listen for its driver, and a browser that ends before it listens fails at once with the last lines of its output.

### Shards

The suites that take longest run in shards, parts of a suite that run side by side on runners of their own and together run every test once. The engine tests under AddressSanitizer run in three shards and under ThreadSanitizer in two, with `test --shard`, as [running the tests](#running-the-tests) describes, and so do the checks of the web, in two shards. The test project runs in two shards, with the variable `HAYLEN_TESTS_SHARD` of the headless player, as [the test project](#the-test-project) describes. Every shard builds its own tree, whose objects come from the compiler cache, so a shard of the engine tests or of the test project waits for no other job, while the shards of the checks of the web wait for the SDKs they take.

### The jobs

GitHub runs at most 20 jobs of a public repository at once, and at most 5 of them on macOS, so the jobs of a run that GitHub cannot start yet wait for a runner. The jobs that other jobs wait for come first in the workflow, so they take the runners first. A job that builds an SDK runs only that, so the jobs that wait for it start as soon as they can.

| Job | Runner | What it does |
| --- | --- | --- |
| `format` | Ubuntu | Installs clang-format 23.1.3, runs `engine format --check`, which checks the C-family sources, the markers of lambdas and raw strings and the Python of the repository with Ruff, and runs `uv run pytest`, the [tests of the tooling](#the-tests-of-the-tooling). |
| `tests` | Ubuntu and macOS, and Windows in the full matrix | Runs `test`, the engine tests in Debug. In the full matrix it then runs [the GPU tests](#the-gpu-tests) in the same build tree on every device that a hosted runner can start, each named with `--graphics-api`, so a device that cannot start fails the job. Linux runs `vulkan` on Mesa lavapipe and `openGl` on Mesa llvmpipe through EGL, both under `xvfb-run`, whose X server without a screen gives the tests of the surfaces beyond the window their windows. Windows installs the Graphics Tools of Windows, whose debug layer validates Direct3D, and runs `direct3D12` and `direct3D11` on WARP with `HAYLEN_TEST_GPU_SOFTWARE=1`. Windows runners have no Vulkan driver and only the OpenGL 1.1 of the system, so Vulkan and OpenGL do not run there. macOS runs `metal` on the paravirtual GPU of the runner. |
| `sanitizers` | Ubuntu | Runs `test --sanitizers address` in three shards and `test --sanitizers thread` in two, which build and run the engine tests with AddressSanitizer and UndefinedBehaviorSanitizer, which catch leaks, uses after free and undefined behavior, and with ThreadSanitizer, which catches data races. |
| `test-project` | Ubuntu | Builds `haylen-headless` and the test library `haylen-native-test` in Debug with `engine build`, and runs [the test project](#the-test-project) in two shards with `build/engine/linux-debug/bin/haylen-headless samples/tests --frames 60000`. It fails when a test raises an error, fails a check or its scene fails to load. |
| `fuzz` | Ubuntu | Installs Clang with its runtime libraries and runs `engine fuzz --seconds 60 --llvm /usr/bin`, which builds the fuzzers and runs each for a minute. |
| `port` | Ubuntu | Runs `uv run pytest -m port tools/tests/extensions`, [the proof of an external port](../platform/ports.md#the-proof-of-an-external-port), which installs an engine port and a backend from outside the tooling and builds, verifies and runs an app with a plugin on them. Then `test --port --sanitizers thread` builds [the test port](#the-test-port) with ThreadSanitizer and plays its app, which checks the worker threads of the loop of Varn that the port pumps. |
| `linux-sdk` and `windows-sdk` | Ubuntu and Windows | Runs `sdk build --target linux` or `sdk build --target windows`, which builds the desktop SDK of the system with the player and the content tool, and hands it to the jobs that build apps. |
| `linux-apps` and `windows-apps` | Ubuntu and Windows | Takes the desktop SDK of its system and builds a project that finds it with `engine consumers --mode package`, whose C++ app without Lua fails the build when it holds a symbol of Lua. On Linux it also builds the project from the sources of the engine with `engine consumers --mode subdirectory`, which runs that app on the headless host with its own application. Creates the starter app with `new build/starter`, the starter C++ app with `new build/starter-cpp --kind cpp` and a plugin from the plugin template with `plugin new build/echo-check`, which `plugin add build/echo-check --app build/starter` adds to the starter app. Runs `app package build/starter --target <system> --format installer --output build/dist`, which builds the C++ library of the plugin, the protected release of the starter app and its `.deb` and AppImage or its installer, after the verification of the build. On Linux it installs the newest CMake for the AppImage generator of CPack and validates the desktop entry with `desktop-file-validate`. Last, it builds the starter C++ app with `app build build/starter-cpp`, which compiles only the code of the app against the SDK, and its protected release with `--config Release`. |
| `web-sdk` | Ubuntu | Runs `sdk build --target web`, which builds the web player and the web SDK, and hands the SDK to the `web` and `apple` jobs. Then it runs `test --gpu --target web` with `--graphics-api webGpu` and `--graphics-api webGl2`, the GPU tests in the headless Chrome of the runner, where WebGPU and WebGL2 draw through the Vulkan of SwiftShader. |
| `web` | Ubuntu | Takes the web SDK of the run and the desktop SDK of Linux for its content tool. Runs `test --target web --shard <shard>` in two shards, the [error screen check](#the-error-screen-check-of-the-web), the [wake lock check](#the-wake-lock-check-of-the-web), the [fullscreen check](#the-fullscreen-check-of-the-web), the [orientation check](#the-orientation-check-of-the-web), the [plugin check](#the-plugin-check-of-the-web), the [editor check](#the-editor-check-of-the-web), the [memory check](#the-memory-check-of-the-web), the [screens check](#the-screens-check-of-the-web), the [canvas check](#the-canvas-check-of-the-web), the [text input check](#the-text-input-check-of-the-web), the [gamepads check](#the-gamepads-check-of-the-web) and the [loading check of the web](#the-loading-check-of-the-web) in the Chrome of the runner on WebGPU and on WebGL2. In its first shard, `test --target web --app samples/tests --config Release` builds the protected web release of the test project with keys made for the job and thrown away with it, verifies it for anything a release never holds and [checks that it starts](#the-start-check-of-an-app-on-the-web). |
| `android-sdk` | Ubuntu | Installs Java 25, NDK 30.0.16248370, CMake 4.1.2 and the Android 37.2 platform. Runs `sdk build --target android`, which builds the SDK of every ABI with the Android libraries in its local Maven repository, and hands it to the `android` job. |
| `android` | Ubuntu | Installs the same tools and takes the Android SDK of the run and the desktop SDK of Linux for its content tool. Creates the starter app and the starter C++ app, gives the starter app an upload key with `app sign build/starter --target android` and runs `app build build/starter --target android --config Release`, which builds the protected release, the library of the app for every ABI and the signed APK, and verifies it for anything a release never holds. Last, `app build build/starter-cpp --target android` builds the C++ app, whose C++ code the CMake external build of Gradle compiles for every ABI against the SDK. |
| `android-ui` | Ubuntu | Installs the NDK, CMake, the emulator and the Android 37 image for x86-64, lets the emulator use KVM and creates a virtual device of the `medium_phone` profile, whose phone screen shows the buttons of the dialogs of the system, with an emulated front camera next to the back camera of the profile, which the camera test of the test project starts. Takes the Android SDK of the run, creates an upload key for the test project and runs `test --target android --app samples/tests --config Release`, [the start check](#the-start-check-of-an-app-on-android) of its protected release, and `test --ui samples/tests --target android`, [the UI tests](#the-ui-tests) of the test project, on that device without a window. |
| `android-gpu` | Ubuntu | Installs the NDK, the platform, the emulator and the Android 37 image for x86-64, lets the emulator use KVM and creates a virtual device. Runs `test --gpu --target android` with `HAYLEN_TEST_GPU_SOFTWARE=1`, which starts that device without a window, drawing through SwiftShader, and runs the GPU tests on every device of the Android build that starts there. Then runs `test --libraries --target android` on the same virtual device, the tests of the Android libraries. |
| `apple-simulator-slices` and `apple-slices` | macOS | Builds one slice of `Haylen.xcframework` in each of eight jobs with the action `.github/actions/apple-slice`, with the architectures of the slice. The `apple-simulator-slices` jobs build `ios-simulator` and `tvos-simulator`, which the `apple-ui` job takes, and come first in the workflow, so the UI tests start once those two slices are built. The `apple-slices` jobs build `macos`, `catalyst`, `ios`, `tvos`, `visionos` and `visionos-simulator`. Each job hands its SDK to the `apple` job, and the slices of macOS and Mac Catalyst also to the `apple-mac-ui` job. |
| `macos-sdk` | macOS | Runs `sdk build --target player`, which builds the desktop SDK of macOS with the player and the content tool, and hands it to the `apple` job. |
| `apple-ui` | macOS | Takes the slices of the iOS and tvOS simulators from the `apple-simulator-slices` jobs, joins them and runs `test --ui samples/tests` with `--target ios-simulator` and `--target tvos-simulator`, [the UI tests](#the-ui-tests) of the test project on the first iPhone and the first Apple TV of the runner. |
| `apple-mac-ui` | macOS | Takes the slices of macOS and Mac Catalyst from the `apple-slices` jobs and joins them, turns on the automation mode of macOS with `automationmodetool`, and runs `test --ui samples/tests --ui-test MacTextInputTests --ui-test KeyboardTests` and `test --ui samples/games/tiny-island` with `--target macos` and `--target catalyst`, [the UI tests](#the-ui-tests) of the text input and the keys of the test project and of the start of Tiny Island on the runner, which nobody else uses. Last, `test --target macos --app samples/games/tiny-island` runs [the quit check](#the-quit-check-of-an-app-on-a-mac) of Tiny Island. |
| `apple` | macOS | Joins the slices into the Apple SDK with `sdk join build/slices/*` and takes the desktop SDK of macOS for its content tool. Creates the starter app and the starter C++ app and runs `app build build/starter --target ios-simulator --config Release`, which builds and verifies the protected release for the iOS simulator, and `app build build/starter-cpp --target ios-simulator`, whose C++ code the generated Xcode project compiles against the SDK. It runs `test --target macos --app build/starter` and `test --target catalyst --app build/starter`, [the quit check](#the-quit-check-of-an-app-on-a-mac) of the starter app as a macOS and as a Mac Catalyst app. Last, it takes the web SDK of the run and checks with `test --target web --app samples/tests --config Release --graphics-api webGpu` that the protected web release of the test project starts on WebGPU, which Chrome draws there through Metal. |

The engine tests run in the `tests` and `sanitizers` jobs, the GPU tests in the `tests`, `web-sdk` and `android-gpu` jobs, the tests of the Android libraries in the `android-gpu` job, the test project in the `test-project` jobs and its UI tests in the `android-ui`, `apple-ui` and `apple-mac-ui` jobs. Devices of this machine and of Device Farm run the UI tests that need real hardware, which no runner of GitHub has. The SDK jobs and the `android` and `apple` jobs check that the SDKs of every target build and that apps build against them, the apps jobs build the installers of the desktops and a C++ app in Debug and Release, the `web` and `apple` jobs check that a protected web release starts on WebGL2 and on WebGPU, and the `android-ui` job that a protected Android release starts on the emulator.
