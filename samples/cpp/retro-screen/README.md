# 📺 Haylen Retro

Haylen Retro is a C++ app sample that draws a 3D scene through the C++ API of the engine and extends the 3D renderer with a plugin of its own. A brass knot turns on a stone pedestal in the sun, and the camera runs the retro screen on its view, a pass of the plugin that splits the red and the blue apart, draws soft scanlines and darkens the corners, as the screen of an old television does. The app runs no Lua, and its package holds `haylen.json` and `content/` alone.

## Running it

The commands run from the root of the repository. The tooling builds it like any app, from the `cpp` section of its `haylen.json`, and compiles its shader with every preparation:

| Where | Command |
| --- | --- |
| This machine, `macos`, `windows` or `linux` | `haylen app run samples/cpp/retro-screen` |
| iPhone and iPad simulator | `haylen app run samples/cpp/retro-screen --target ios-simulator` |
| Android device or emulator | `haylen app run samples/cpp/retro-screen --target android --device <serial>` |
| Browser | `haylen app run samples/cpp/retro-screen --target web` |

## How it extends the renderer

The application adds the plugin `RetroScreen` to its plugin set in `Application::configurePlugins`. The plugin requires the service of the 3D graphics plugin, so it starts after the renderer exists. In its `start` it loads the shader of the app, makes a `graphics3d::PostMaterial3D` of it at the stage of the display, sets its uniforms by name and offers it to the views with `Renderer3D::addPostEffect` under the name `retroScreen`, with the lifetime of the plugin as its owner, so the effect ends with the plugin. The scene builds a `graphics3d::RenderWorld3D` with meshes of `graphics3d::Primitives3D`, a hemisphere light and a sun that casts shadows, and its camera names `retroScreen` in `post.effects`, so every view of that camera runs the pass. The [rendering guide](../../../docs/3d/rendering.md#post-materials) explains post materials, and the [plugins guide](../../../docs/core/plugins.md) explains the plugins of C++.

```cpp
void RetroScreen::start(haylen::core::Engine& engine) {
    const haylen::graphics::Shader shader = engine.getAssets().load<haylen::graphics::Shader>("shader", "shaders/retro-screen.shader");
    const auto material = std::make_shared<PostMaterial3D>(engine.getGraphics(), PostMaterial3D::Options{.shader = shader});
    material->set("strength", kStrength);
    engine.getService<haylen::graphics3d::Graphics3DPlugin>().getRenderer().addPostEffect(std::string(kEffect), material, getLifetime());
}
```

## Files

| File | What it holds |
| --- | --- |
| `haylen.json` | The identity, the window, the design resolution, the `cpp` section that names `src/` and the features of 3D it draws with. |
| `src/RetroApp.cpp` | The application, with its scene nested inside it, `Application::create()` and `Application::configureProcess()`. |
| `src/RetroScreen.hpp` and `src/RetroScreen.cpp` | The plugin that adds the retro screen to the 3D renderer. |
| `content/shaders/retro-screen.glsl` | The source of the post material, which includes `haylen/post3d.glsl`. |
