# 📚 Haylen documentation

The documentation of Haylen has two parts, the guides and the reference. The guides explain how each block of the engine works, and the reference lists the whole Lua API, the manifests and the commands. Each block has its own index with its pages. The recipes beside them are whole small apps to start from. An AI that writes an app reads the short guide [`llms.txt`](llms.txt) first. New to Haylen? Start with the [quick start](../README.md#quick-start), then read the [Lua guide](core/lua.md) and the [lifecycle guide](core/lifecycle.md).

## Guides

| Name | Description | Link |
| --- | --- | --- |
| 📐 2D | The 2D block holds the modules that build 2D games and apps, starting with the conventions that every 2D module follows: the renderer with its canvases, cameras and batching, retained node trees, frame and skeletal animation, particles, lighting, physics, Tiled maps, navigation, spatial queries and procedural generation. Their Lua modules end with `2d`, next to the modules of 3D, which end with `3d`. | [`2d/README.md`](2d/README.md) |
| 🧊 3D | The 3D block holds what builds 3D games and apps, starting with the conventions that every 3D module follows. Its Lua modules end with `3d`, next to the 2D modules, while the math of both dimensions lives in `haylen.math` and its guide in the core block. | [`3d/README.md`](3d/README.md) |
| 🔊 Audio | Audio mixes sounds and music through buses with effects, follows the pause and the sessions of each platform and places sounds in the world. | [`audio/README.md`](audio/README.md) |
| 📦 Content | Content brings the files of an app to the device and into memory, protects them in releases and updates them. | [`content/README.md`](content/README.md) |
| ⚙️ Core | The core runs an app: the engine and its plugins, the frame, the threads, the Lua runtime, scenes, events, timers, tweens and jobs, and the values and services that every other module builds on. | [`core/README.md`](core/README.md) |
| 🎨 Graphics | Graphics draws everything an app shows: the GPU device and its graphics APIs, textures and render targets, the 2D renderer with its canvases, cameras and batching, shaders, text in every script and the mapping of design units to the screen. | [`graphics/README.md`](graphics/README.md) |
| 🎮 Input | Input reads every device and gives gameplay named actions, with the timing that action games need. | [`input/README.md`](input/README.md) |
| 🌐 Network | Network reaches servers and peers from every platform, with every result on the frame thread. | [`network/README.md`](network/README.md) |
| 📱 Platform | Platform covers the window and the device, the services every platform offers, the ways an app reaches native code and the ports of the engine to other platforms. | [`platform/README.md`](platform/README.md) |
| 🛠️ Tools | Tools build, test, debug and ship the engine and its apps. | [`tools/README.md`](tools/README.md) |
| 🪟 UI | The UI draws the interface players see and the tools developers use, in design units, inside the safe area and with themes. | [`ui/README.md`](ui/README.md) |
| 🥽 XR | XR shows an app in a headset, over the world through the camera of a phone or inside a window that follows the viewer, through the runtimes of XR of the engine, the platform and plugins. | [`xr/README.md`](xr/README.md) |

## Reference

| Name | Description | Link |
| --- | --- | --- |
| 📖 Lua API | Every Lua module of Haylen, with its functions, types, options, events and errors. | [`lua-api/README.md`](lua-api/README.md) |
| 📋 Manifests and commands | Every key of `haylen.json`, `plugin.json` and `haylen-sdk.json`, and every command of `haylen` with its options and its result. | [`reference/README.md`](reference/README.md) |

## Recipes

| Name | Description | Link |
| --- | --- | --- |
| 🍳 Recipes | Whole small apps in 2D and 3D to copy and change: a character, a car, a camera, a menu, sound, controls, physics, particles, saves, animation and light. | [`recipes/README.md`](recipes/README.md) |
