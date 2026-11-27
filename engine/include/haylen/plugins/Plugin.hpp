#pragma once

#include <span>
#include <string>
#include <string_view>

namespace haylen::platform {
struct Event;
}

namespace haylen::core {
class Engine;
struct SceneView;
} // namespace haylen::core

namespace haylen::plugins {

// A self-contained engine module. Built-in subsystems and extensions from other projects use this same interface, and every hook runs on the frame thread.
class Plugin {
  public:
    virtual ~Plugin() = default;

    [[nodiscard]] virtual std::string_view getName() const noexcept = 0;

    virtual void start(core::Engine& engine);
    virtual void stop(core::Engine& engine);
    // Hears the input of the player, keys, text, the mouse and touches, as the platform reports it. Every other fact, such as the app going to the background, reaches the plugin as an event of the event bus, which the plugin listens to from its `start`.
    virtual void event(core::Engine& engine, const platform::Event& event);
    virtual void beginFrame(core::Engine& engine, float deltaSeconds);
    virtual void fixedUpdate(core::Engine& engine, float stepSeconds);
    virtual void update(core::Engine& engine, float deltaSeconds);

    // Runs after the scenes updated in the frame, so a plugin works on what the app changed in its updates before anything draws, such as the world transforms of a tree of nodes that the app moved.
    virtual void lateUpdate(core::Engine& engine, float deltaSeconds);
    virtual void render(core::Engine& engine);

    // Draws the interface of one view of the frame above its scenes. Every view gets the call in the order the views render, and most plugins draw only in the current view, while the UI draws the GUIs of the scenes of each view into its image.
    virtual void renderUi(core::Engine& engine, const core::SceneView& view);

    // Draws above everything else once per frame, including scene transitions and the error screen, which suits debug displays.
    virtual void renderOverlay(core::Engine& engine);
    virtual void endFrame(core::Engine& engine);

    // Whether the plugin takes the next press of the back button of the platform, such as the UI while a popup is open, so the press never leaves the app.
    [[nodiscard]] virtual bool isCapturingBack() const;

    // Whether the frame that just rendered drew everything the plugin had to draw, with nothing of it still loading, such as the UI while a picture it shows has not arrived. The engine asks it after each frame that renders, and the platform shows the app for the first time with such a frame.
    [[nodiscard]] virtual bool isFrameComplete() const;

    // Whether what the plugin draws still changes by itself, without input, such as a list that glides, a video that plays or particles that live, so an app that redraws only on change draws the next frame. The engine asks it before each frame of such an app, and a plugin answers it until what it shows rests.
    [[nodiscard]] virtual bool isAnimating() const;

    // Hears the package paths that changed while the app runs in development, after the assets read from them reloaded, so a plugin rebuilds what it built from files outside the asset cache.
    virtual void packageChanged(core::Engine& engine, std::span<const std::string> paths);
};

} // namespace haylen::plugins
