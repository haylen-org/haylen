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
The engine for games, multimedia apps and applications, with a fast C++20 core, a complete Lua API and one app for every platform.
</p>

<br>

## What Haylen is

Haylen is an engine for games, multimedia apps and applications. It draws in 2D and in 3D. The two live side by side, so one app can mix them, and neither depends on the other.

You write apps in Lua. The core of the engine is C++20, and its whole API reaches Lua through the [Varn](https://github.com/varn-org/varn) runtime. Everything that Lua does is open to C++ too, so an app can also be written in C++ alone.

An app is a folder. It holds `haylen.json`, its Lua modules under `source/` and its assets under `content/`. The same folder runs on every platform. Haylen makes the native project of each platform from `haylen.json` when it builds, so you keep only your own code, assets and settings.

The engine compiles once for each target, into an SDK. Every app of the machine links that SDK, so building an app never compiles the engine.

## Features

- 🎨 **2D:** Sprites, batches, shapes with smooth edges, meshes, nine-slices, cameras, parallax, custom shaders, lights with shadows, post-processing and Tiled maps.
- 🧊 **3D:** Lit materials, lights with shadows, skies, light from images and probes, glTF 2.0 models, gaussian splats, water, vegetation, terrain, surface shaders of your own and a chain of effects of the camera.
- 🎞️ **Animation:** Frame animations, skeletons in 2D and 3D, inverse kinematics, morph targets, state graphs, tweens, timelines and particles.
- 🧱 **Physics:** Bodies, joints, sensors, casts, characters, vehicles, ragdolls and fracture in 2D and 3D. The same steps end in the same state, to the bit, on every platform.
- 🧭 **Gameplay:** Path finding, navigation meshes, crowds, spatial queries, procedural generation, state machines, behavior trees, utility AI and branching conversations.
- 🧩 **Interfaces:** Themed components, screens with stacks, tabs and sheets, focus for the keyboard, gamepads and remotes, safe areas, layouts from right to left and screen readers.
- 🔤 **Text:** Every script in both directions, sharp at any size, with rich text, translations and the numbers and dates of each language.
- 🔊 **Sound and video:** Sounds, streamed music, buses, effects, positional and binaural audio, and videos that play into a texture.
- 🎮 **Input:** Keyboard, mouse, touch, gestures, gamepads and TV remotes behind one map of actions.
- 🌍 **Network:** HTTP, sockets and WebSockets that never block a frame, and matches with rollback, prediction or replicated state, over direct connections or a dedicated server.
- 🥽 **XR:** Sessions of virtual and augmented reality, controllers, hands, anchors and interfaces on panels in the world.
- 💾 **Storage and content:** Preferences, save slots with backups, protected releases, downloads on demand and updates that apply on the next start.
- 🔁 **Development:** Hot reload that keeps the state of the app, a Lua debugger for editors, a console, an inspector and an error screen that keeps the app alive.

<p align="center">
    <img width="49%" src="extras/images/haylen-aces.jpg" alt="Planes seen from above fight over a sea of islands in Haylen Aces, a 2D game for many players">
    <img width="49%" src="extras/images/haylen-bolts.jpg" alt="A yellow van in the streets of a city in Haylen Bolts, a 3D game">
</p>

## An app in Lua

The entry point of an app is `source/main.lua`. This one pushes a scene that draws a text in the middle of the screen. An app draws in design units, 1920 by 1080 by default, and Haylen fits them to every screen:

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

The test project shows every feature this way, with its scene, the Lua that makes it and the controls that change it:

<p align="center">
    <img src="extras/images/sky-of-a-day.jpg" alt="A bay with a lighthouse in the evening, over the Lua that makes its sky and beside the controls of the hour and the moon">
</p>

## The same app in C++

A C++ app reaches the same scenes, renderers and services through classes. It goes through the same commands and targets, and it holds no Lua unless it asks for it. The sample [Haylen Marble](samples/cpp/marble-isles/README.md) is a whole 3D game in C++, and this is the smallest app:

```cpp
#include <memory>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/text/FontLibrary.hpp"

namespace app {

class Hello final : public haylen::core::Application {
  public:
    void start(haylen::core::Engine& engine) override {
        engine.getService<haylen::core::SceneManager>().push(std::make_shared<Greeting>());
    }

  private:
    class Greeting final : public haylen::core::Scene {
      public:
        void render(haylen::core::Engine& engine) override {
            haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();
            renderer.drawText(*engine.getService<haylen::text::FontLibrary>().getDefaultFont(), "Hello, Haylen", {960.0F, 540.0F}, {.size = 96.0F, .anchor = {0.5F, 0.5F}});
        }
    };
};

} // namespace app

std::unique_ptr<haylen::core::Application> haylen::core::Application::create() {
    return std::make_unique<app::Hello>();
}

void haylen::core::Application::configureProcess(haylen::core::PluginSet&) {}
```

[Haylen Marble](samples/cpp/marble-isles/README.md) is a whole 3D game made this way, in C++ alone:

<p align="center">
    <img src="extras/images/haylen-marble.jpg" alt="A glass marble at the foot of a wooden bridge between islands that float over the clouds in Haylen Marble, a 3D game in C++">
</p>

## Plugins

Every part of the engine is a plugin, and your plugins join it in the same way. They speak a contract in plain C, so any language that calls C can write one, with its source or as a closed binary. A plugin can:

- Add to a part of the engine, such as a tone mapping, a font format, a decoder of images or sounds, a component of the interface or a transport of the network.
- Take the place of a part, such as the physics backend, the GPU device or the output of the sound.
- Bring native code in Swift, Objective-C, Kotlin, Java, JavaScript or C++ behind one Lua API, such as a camera or a store.
- Run apps written in another language.

An app lists its plugins in `haylen.json`. It can also leave out the parts of the engine that it does not use, such as 3D or physics, and they never reach its binary.

<p align="center">
    <img src="extras/images/haylen-music.jpg" alt="Haylen Music playing a song, an app whose interface is made with Haylen">
</p>

## Platforms

| | Platform | Graphics APIs |
| --- | --- | --- |
| 🍎 | macOS | Metal |
| 🪟 | Windows | Direct3D 12, Direct3D 11, Vulkan and OpenGL |
| 🐧 | Linux | Vulkan and OpenGL |
| 📱 | iOS and iPadOS | Metal |
| 💻 | Mac Catalyst | Metal |
| 📺 | tvOS | Metal |
| 🥽 | visionOS | Metal |
| 🤖 | Android phones, tablets and TVs | Vulkan and OpenGL ES |
| 🌐 | Web | WebGPU and WebGL2 |

A build carries every graphics API of its platform. It uses the first one that starts on the machine, in the order of the table, and an app or a player can ask for another.

Watches of Wear OS and cars of Android Automotive OS take Android builds of their own. The same app also runs as a dedicated server on macOS, Windows and Linux, without a window, a GPU or an audio device.

An XR session shows in the window of every platform, and a simulator in development stands in for a headset. The engine also holds the runtimes of WebXR, OpenXR and the immersive spaces of visionOS. No physical headset ran them yet, and visionOS apps have run on the simulator alone.

A game console needs a port in a private repository, since its SDK is private too. The engine holds the mechanism for such ports and no port of a console.

## Quick start

You need [uv](https://docs.astral.sh/uv), which brings Python, CMake and Ninja in the versions that Haylen pins, and the compiler of your system:

| System | What to install |
| --- | --- |
| macOS | Xcode and its Metal toolchain, which `xcodebuild -downloadComponent MetalToolchain` installs |
| Windows | Visual Studio with the C++ workload, Git for Windows and Strawberry Perl, and a developer command prompt to run the commands in |
| Linux | Clang 21 or newer with lld and LLVM, GNU Make, GNU patch, and the development packages of the window system |

Android also needs the Android SDK with its NDK and a JDK. The [build guide](docs/tools/build.md#requirements) names every package with its version. Other tools, such as Gradle and the Emscripten SDK of the web, download with the first build that needs them.

Get Haylen and check the machine. The command `doctor` lists every target with the tools that this machine has and lacks for it:

```sh
git clone https://github.com/haylen-org/haylen.git
cd haylen
./haylen doctor
```

Create an app and run it. On Windows, write `.\haylen` instead of `./haylen`:

```sh
./haylen app new ~/apps/my-app --name "My App" --identifier com.example.myapp
./haylen app run ~/apps/my-app
```

The app opens in the desktop player. Edit `source/main.lua`, save it, and the running app takes the change.

The first run compiles the engine. That takes about ten minutes with a warm compiler cache and up to an hour without one. Later runs reuse the SDK.

Name a target to run the same app somewhere else, such as `web`, `android` or `ios-simulator`:

```sh
./haylen app run ~/apps/my-app --target web
```

An app in C++ starts with `--kind cpp`:

```sh
./haylen app new ~/apps/my-cpp-app --kind cpp
./haylen app run ~/apps/my-cpp-app
```

Put the root of the repository on `PATH` to run `haylen` from any folder, the way the output of the commands and the docs write it.

## Made with AI in mind

Coding agents write correct apps with Haylen, because they can look everything up and check what they made:

- The short guide [`docs/llms.txt`](docs/llms.txt), which every engine SDK holds too, says what an app is made of, the rules that cause most mistakes and where each subject is. An agent reads it whole before it writes an app.
- The [recipes](docs/recipes/README.md) are whole small apps to start from, in 2D, in 3D and of interface, and the tests of the engine play every one.
- The C++ and Lua APIs share one vocabulary, and every Lua module has a complete reference with examples.
- An error says what was wrong and what is expected.
- One command, `haylen`, builds, runs, checks and tests everything, and the headless player runs a whole app without a window.
- The test project shows every feature on a page of its own, with a code and the Lua that does it.
- The file [`AGENTS.md`](AGENTS.md) holds the rules that every change follows.

## Documentation

The [documentation](docs/README.md) explains how every part of Haylen works, from the architecture to shipping an app. It also lists the whole Lua API, every key of the manifests and every command.

## Samples

The samples are whole games and apps to run, read and change. Each one runs with `haylen app run` and its folder, and its page tells its controls and how it is made:

| Sample | What it is | Folder |
| --- | --- | --- |
| Haylen Aces | A game of planes for many players, over the three network models | [`samples/games/sky-arena`](samples/games/sky-arena/README.md) |
| Haylen Atoll | A living island on a table, for headsets and flat screens | [`samples/xr/tabletop-island`](samples/xr/tabletop-island/README.md) |
| Haylen Bolts | An open world in 3D, with a van and robots that run wild | [`samples/games/bolt-city`](samples/games/bolt-city/README.md) |
| Haylen Dashboard | The cockpit of an electric car | [`samples/apps/car-dashboard`](samples/apps/car-dashboard/README.md) |
| Haylen Embedding | The engine inside a C++ project of your own | [`samples/cpp/embedding`](samples/cpp/embedding/README.md) |
| Haylen Home | A wall panel for a home, with an app for the watch | [`samples/apps/smart-home`](samples/apps/smart-home/README.md) |
| Haylen Island | A survival game in 2D around a campfire | [`samples/games/tiny-island`](samples/games/tiny-island/README.md) |
| Haylen Lanterns | A 3D game of light and boats in a dark cove | [`samples/games/lantern-cove`](samples/games/lantern-cove/README.md) |
| Haylen Marble | A 3D game in C++ alone, on islands in the sky | [`samples/cpp/marble-isles`](samples/cpp/marble-isles/README.md) |
| Haylen Music | A music player with thousands of songs | [`samples/apps/music-streaming`](samples/apps/music-streaming/README.md) |
| Haylen Photos | A feed of pictures, with stories, profiles and messages | [`samples/apps/photo-social`](samples/apps/photo-social/README.md) |
| Haylen Quest | A tiny game that lives above the taskbar | [`samples/games/taskbar-quest`](samples/games/taskbar-quest/README.md) |
| Haylen Rides | A ride service over the map of a city | [`samples/apps/ride-hailing`](samples/apps/ride-hailing/README.md) |
| Haylen Tests | The test project, with a page for every feature of the engine | [`samples/tests`](samples/tests/README.md) |

## License

Haylen is free for personal and commercial work, forever, under the [MIT License](LICENSE). There is no fee, no royalty and no paid tier. Every contribution, whether code, art, sounds or any other content, becomes part of Haylen under the same license, as [CONTRIBUTING.md](CONTRIBUTING.md) explains.
