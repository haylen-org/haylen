#pragma once

#include <memory>
#include <vector>

#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::plugins {

// Owns the 3D renderer of the engine and the shader packages of 3D that the app declares the features of, and adds the renderer to the frame composer as a source of the frame, so the views of 3D take their places among the canvases of 2D, and offers the scene transitions of 3D to the scene manager by their names. A plugin draws in 3D through `getRenderer`.
class Graphics3DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.graphics3d.Graphics3DPlugin";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // The captures of the renderer draw their next frame once the app drew, over everything else of the frame, and a frame whose views or captures waited for the shader packages of 3D is incomplete.
    void renderOverlay(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    // Throws `std::logic_error` before the plugin starts and after it stops.
    [[nodiscard]] graphics3d::Renderer3D& getRenderer() const;
    [[nodiscard]] const graphics3d::Shaders3D& getShaders() const;

  private:
    // A view that adapts its exposure keeps moving it, a capture draws over several frames and a view waits for the shader packages of 3D to read, so an app that redraws on change keeps drawing while one does.
    [[nodiscard]] bool isMoving() const;

    std::unique_ptr<graphics3d::Shaders3D> shaders;
    std::unique_ptr<graphics3d::Renderer3D> renderer;
    std::vector<core::Connection> transitions;
};

} // namespace haylen::plugins
