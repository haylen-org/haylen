# 🧾 `haylen-sdk.json`

This page lists every field of `haylen-sdk.json`, the manifest that an engine port writes into the folder of every engine SDK it installs, which the schema `tools/haylen/schemas/haylen-sdk.schema.json` checks. The tooling reads it to pick the slice of each target, and nothing else writes it, so a manifest that is outdated or damaged is built again with `haylen sdk build`. The [build guide](../tools/build.md#engine-sdks) explains what an SDK is and what each engine port puts in it.

## Fields

| Field | Meaning |
| --- | --- |
| `format` | The version of the format of the manifest, `1`. |
| `port`, `portVersion` | The engine port that built the SDK and its version. |
| `engineVersion` | The version of `engine/VERSION`. |
| `revision` | A hash of the engine sources that built the SDK, which changes with any file of `engine/` that reaches an SDK. The tests and the benchmarks never reach one, so a change to `engine/tests`, `engine/bench` or the folders `tests` and `bench` of `engine/lua` keeps every SDK current. |
| `configuration` | `Debug` or `Release`. |
| `slices` | One slice per system and environment, each with its `system`, `environment` (`host`, `device` or `simulator`), `architectures`, `abi`, `toolchain`, the C++ `runtime` it links, its `minimumSystemVersion`, its `graphicsApis`, its `xrRuntimes`, the XR runtimes that its engine compiles, `inline` and `simulator` everywhere, `openXr` on Windows, Linux and Android, `compositorServices` on visionOS and `webXr` on the web, which an app build that turns on `xr.openXr` requires, the `capabilities` of the system that the engine uses there, such as `dynamicLibraries`, its `libraries` by name, `haylen` with the engine, `haylen-runtime`, `haylen-lua` with the Lua layer, `haylen-player` with the Lua player and, on the desktops, `haylen-server` with the dedicated server and `haylen-test` with the GoogleTest of the test kit, each with its file relative to the SDK folder, while the Apple slices hold the runtime in `haylen` and the Lua player in `haylen-lua`, its `linkage`, `static` for the slices that apps link or `dynamic` for the dynamic runtime of the web SDK, which no app build takes, and its `files` by name, among them `shaders`, the folder whose `haylen-shaders` holds the full shader packages of 3D of the slice, one folder that every slice of the Android SDK shares, which every app build strips to the features of 3D of the app. |
| `licenses` of a slice | What the libraries of the slice carry from others, each with its `name`, its `license`, the SPDX name such as `MIT`, the `file` with its text, the `libraries` of the SDK that carry it, such as `haylen` or `haylen-lua`, and the `plugins`, the optional plugins of the engine that bring it. A build gives an app the texts of what it links, as [the notices of an app](../tools/distribution.md#the-notices-of-an-app) describe. |
| `hostTools` | The programs that run on the machine that builds apps, never on the target, each with its `name`, `system`, `architecture` and `path`, such as the content tool `haylen-content` and the model tool `haylen-model`. |
| `files` | The files that every slice shares, by name. |
