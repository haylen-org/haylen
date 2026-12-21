#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerProvider.hpp"
#include "haylen/debug/DrawingsClient.hpp"

namespace haylen::physics2d {
class PhysicsWorld2D;
}

namespace haylen::physics2d {

// Keeps the Box2D worlds of the app and draws the bodies, shapes, joints and contacts of every live world for the `physics2d` debug drawing, which it adds to `haylen.debug.Drawings` while that service runs.
class Physics2DPlugin final : public core::Plugin, public debug::DrawerProvider {
  public:
    static constexpr std::string_view kDrawing = "physics2d";

    // A world that the debug drawing shows until it is destroyed, gone or its link ends, which the owner of the world ends when it ends, so the world of a scene that unloaded or a world that `destroy` ended never draws again, even before the collector frees it. A blocked world skips the drawing.
    class TrackedWorld final : public core::Connection::Link {
      public:
        explicit TrackedWorld(const std::shared_ptr<PhysicsWorld2D>& tracked);

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override;
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override;

        // Returns the world while it lives, is not destroyed and its link holds, or null.
        [[nodiscard]] std::shared_ptr<PhysicsWorld2D> lock() const;

      private:
        std::weak_ptr<PhysicsWorld2D> world;
        bool connected = true;
        bool blocked = false;
    };

    static constexpr std::string_view kService = "haylen.physics2d.Physics2D";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    // Keeps a world for the debug drawing, and for the frames of an app that redraws on change while its bodies are awake, for as long as it lives and the returned link holds, which the owner of the world ends.
    [[nodiscard]] std::shared_ptr<TrackedWorld> track(const std::shared_ptr<PhysicsWorld2D>& world);

  private:
    // Whether a world that its owner does not hold has awake bodies, which move at its next step.
    [[nodiscard]] bool isMoving() const;

    // Worlds draw in world and render target canvases, whose units are the units of the worlds.
    void draw(debug::DebugDrawClient target) override;

    std::vector<std::shared_ptr<TrackedWorld>> worlds;
    HaylenObject drawingsObject{};
    debug::DrawingsClient drawings;
    HaylenHandle drawer = 0;
};

} // namespace haylen::physics2d
