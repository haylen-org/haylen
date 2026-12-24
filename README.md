<p align="center">
    <a href="https://github.com/haylen-org/haylen" target="_blank" rel="noopener noreferrer"><img width="120" src="extras/images/symbol.svg" alt=""></a>
</p>

<h1 align="center">Haylen</h1>

<p align="center">
    <a href="https://github.com/haylen-org/haylen/actions/workflows/ci.yml"><img src="https://github.com/haylen-org/haylen/actions/workflows/ci.yml/badge.svg" alt="Haylen - CI"></a>
    <a href="https://github.com/haylen-org/haylen/blob/main/LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="License: MIT"></a>
    <a href="https://isocpp.org"><img src="https://img.shields.io/badge/C%2B%2B-20-00599C.svg" alt="C++ 20"></a>
    <a href="https://github.com/varn-org/varn"><img src="https://img.shields.io/badge/Lua-Varn-000080.svg" alt="Lua through Varn"></a>
</p>

<p align="center">
The engine for games, multimedia apps and applications, with a fast C++20 core, a complete Lua API and one app package for every platform.
</p>

<br>

## What Haylen is

Haylen is a reusable engine for games, multimedia apps and applications. It draws in 2D and in 3D, in windows, in headsets and over the world through a camera. Its core is C++20, and its whole API is exported to Lua through the [Varn](https://github.com/varn-org/varn) runtime, so apps are written in Lua while every capability stays usable from C++.

An app is a package: a folder or a zip file with `haylen.json`, its Lua modules under `source/` and its assets under `content/`. The same package runs on every platform. The engine is built once into an SDK for each target, and apps link that SDK, so building an app never compiles the engine. The native project of each platform is generated for every build from `haylen.json`, so an app keeps only its own code, assets and settings.

## Made with AI in mind

Haylen is built so that coding agents write correct apps and extend the engine with confidence. The names of the C++ and Lua APIs follow one vocabulary, every Lua module has a complete reference with a runnable example of every capability, error messages say what was wrong and what is expected, and [`AGENTS.md`](AGENTS.md) holds the rules that every change follows. One command, `haylen`, builds, runs, checks and tests everything, the headless player runs a whole app without a window, and the test project shows every feature with a code, so an agent can verify what it built.

## Platforms

| | Platform | Graphics APIs |
| --- | --- | --- |
| 🍎 | macOS | Metal |
| 🪟 | Windows | Direct3D 12, Direct3D 11, Vulkan and OpenGL |
| 🐧 | Linux | Vulkan and OpenGL |
| 📱 | iOS and iPadOS | Metal |
| 💻 | Mac Catalyst | Metal |
| 📺 | tvOS | Metal |
| 🤖 | Android phones, tablets and TVs from one APK, watches and cars in builds of their own | Vulkan and OpenGL ES |
| 🌐 | Web | WebGPU and WebGL2 |
| 🥽 | visionOS | Metal |

XR runs through WebXR in browsers, OpenXR on Windows, Linux and Android and the immersive spaces of visionOS, next to the window of the app. A plugin can bring another XR system, such as the augmented reality of a phone.

The same app also runs as a dedicated server, without a window, a GPU or an audio device, on macOS, Windows and Linux.

Each build carries every graphics API of its platform and uses the first one that starts on the machine, in the order of the table, while the app or its player can ask for another. Game consoles need a port in a private repository, which the engine is built to take.

The guide to distribution in the documentation lists the minimum versions and how each platform runs.

## Features

- 🎨 **2D rendering:** sprites, batches, shapes with smooth edges, meshes, nine-slices, cameras, parallax, render targets, custom shaders, lighting with shadows and post-processing.
- 🧊 **3D rendering:** lit materials with textures and layers, lights with shadows, skies and image-based light, glTF 2.0 models, gaussian splats, water, vegetation, terrain, surface shaders of your own and a chain of effects of the camera.
- 🎞️ **Animation:** frame animations, state graphs, skeletons in 2D and 3D, inverse kinematics, morph targets, tweens and timelines, particle effects and chains for procedural animation.
- 🧱 **Physics:** bodies, joints, sensors, casts, characters, vehicles, ragdolls and fracture in 2D and 3D, with steps that end in the same state on every platform. It adds ropes, fluids and terrain that breaks in 2D, and chains, soft bodies, boats and articulations in 3D.
- 🥽 **XR:** sessions of virtual and augmented reality, controllers and hands, anchors, layers and GUIs on panels in the world.
- 🗺️ **Tiled maps:** every orientation, animated tiles, parallax, collision, objects and worlds.
- 🧭 **Gameplay:** path finding, navigation meshes and crowds in 2D and 3D, spatial queries, procedural generation, state machines, behavior trees, utility AI and branching conversations.
- 🧩 **UI:** themed components, screens with stacks, tabs and sheets, focus navigation for every device, safe areas, right-to-left layouts and screen readers.
- 🔤 **Text:** every script in both directions, distance field and bitmap fonts, rich text and localization.
- 🔊 **Audio:** sounds, streamed music, buses, effects, positional and binaural audio in 2D and 3D and mobile audio sessions.
- 🎬 **Video:** files that play into a texture through the decoder of the platform or of a plugin, with their sound in the mixer.
- 🎮 **Input:** keyboard, mouse, touch, gestures, gamepads, TV remotes and the controllers of XR behind one action map.
- 🌍 **Network:** HTTP, sockets and WebSocket connections that never block the frame, and matches of several players with rollback, replicated state or prediction, over direct connections or a dedicated server.
- 💾 **Storage:** preferences, private files and save slots with backups, versions and migrations.
- 📦 **Content:** models and textures prepared for the GPU of each platform, protected releases, on-demand downloads and updates that apply on the next start.
- 🔌 **Plugins:** native code in Swift, Objective-C, Kotlin, Java, JavaScript and C++ behind one Lua API, and parts that add to the engine or replace what it does.
- 🔁 **Development:** hot reload, a Lua debugger for editors, a console, an inspector, statistics, GPU captures and an error screen that keeps the app alive.
- 🛠️ **Tools:** one command that creates, runs, checks, packages and tests apps on every platform.

## Quick start

The command line of Haylen needs only [uv](https://docs.astral.sh/uv), which brings the Python it runs on, its packages and the CMake, Ninja and clang-format that the builds run, all at the versions of its lock. Building the engine also needs the compiler of the platform: Xcode on macOS, Visual Studio with the C++ workload on Windows, and Clang with lld and LLVM on Linux. Android needs the Android SDK with its NDK and a JDK. The command `haylen doctor` shows what this machine has and lacks for every target. Other tools, such as Gradle and the Emscripten SDK of the web, download with the first build that needs them.

The script `haylen` at the root of the repository, or `haylen.cmd` on Windows, runs the tooling through uv. Get the repository, check the machine, create an app and run it:

```sh
git clone https://github.com/haylen-org/haylen.git
cd haylen
./haylen doctor
./haylen app new ~/apps/my-app --name "My App" --identifier com.example.myapp
./haylen app run ~/apps/my-app
```

The command `app new` writes a starter app with its `haylen.json`, and `app run` plays it in the desktop player with hot reload. The first run of a target compiles the engine into the SDK that the apps of the target link, as `sdk build` does, which takes about ten minutes with a warm compiler cache and up to an hour without one, and later runs reuse it. For another target, name it, such as `ios-simulator`, `android` or `web`:

```sh
./haylen app run ~/apps/my-app --target web
```

An app written in C++ starts the same way and goes through the same targets, with its C++ code compiled against the SDK:

```sh
./haylen app new ~/apps/my-cpp-app --kind cpp
./haylen app run ~/apps/my-cpp-app --target ios-simulator
```

Put the root of the repository on `PATH` to run `haylen` from any folder.

The entry point of a Lua app is `source/main.lua`. The smallest one pushes a scene that draws a text in the middle of the screen, in the 1920 by 1080 units that every app designs for by default:

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, 'Hello, Haylen', 960, 540, {size = 96, anchor = {0.5, 0.5}})
    end,
})
```

## Documentation

The [documentation](docs/README.md) explains how every block of Haylen works, from the architecture to building and shipping apps, and lists the whole Lua API with an example for each capability.

## License

Haylen is free for personal and commercial work, forever, under the [MIT License](LICENSE). Every contribution, whether code, art, sounds or any other content, becomes part of Haylen under the same license, as [CONTRIBUTING.md](CONTRIBUTING.md) explains.
