#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/BackendRegistry2D.hpp"
#include "haylen/2d/physics/CollisionCategories2D.hpp"
#include "haylen/2d/physics/WorldSettings2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerProvider.hpp"
#include "haylen/debug/DrawingsClient.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::physics2d {
class World2D;
}

namespace haylen::physics2d {

// Holds the backends of 2D physics, with the built-in `box2d` registered as the selected one, and makes the worlds of the app with the settings that the `physics2d` section of `haylen.json` gives every world. A plugin adds its own backend through `getBackends` in its `start`, which runs after this one, and selects it there. It draws the bodies, shapes, joints and contacts of every live world for the `physics2d` debug drawing, which it adds to `haylen.debug.Drawings` while that service runs.
class Physics2DPlugin final : public core::Plugin, public debug::DrawerProvider {
  public:
    static constexpr std::string_view kDrawing = "physics2d";
    static constexpr std::string_view kSection = "physics2d";

    // The world of an owner, which ends with its owner, such as the scene that made it, and destroys the world. Blocking it changes nothing, since the app decides when a world steps.
    class OwnedWorld final : public core::Connection::Link {
      public:
        explicit OwnedWorld(const std::shared_ptr<World2D>& owned);

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override;
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override;

      private:
        std::weak_ptr<World2D> world;
        bool blocked = false;
    };

    // Worlds step on at most this many threads unless their settings ask for more, because the solver gains little from more workers and slow cores hold it back.
    static constexpr int kDefaultThreads = 4;

    static constexpr std::string_view kService = "haylen.physics2d.Physics2D";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    [[nodiscard]] BackendRegistry2D& getBackends() noexcept {
        return backends;
    }

    // The settings of `haylen.json` that every world starts from, with as many threads as the workers of the engine, up to `kDefaultThreads`, unless the section names them.
    [[nodiscard]] const WorldSettings2D& getDefaultSettings() const noexcept {
        return defaults;
    }

    // The names of the collision categories of `physics2d.categories` in `haylen.json`.
    [[nodiscard]] const CollisionCategories2D& getCategories() const noexcept {
        return categories;
    }

    // Makes a world with the selected backend, or with a backend of `getBackends`, on the job system of the engine, which the debug drawing shows and whose awake bodies ask for the frames of an app that redraws on change while it lives and is not destroyed. Throws as `World2D` does.
    [[nodiscard]] std::shared_ptr<World2D> createWorld(const WorldSettings2D& settings);
    [[nodiscard]] std::shared_ptr<World2D> createWorld(const WorldSettings2D& settings, Backend2D& backend);

  private:
    // Whether a world that its owner does not hold has awake bodies, which move at its next step.
    [[nodiscard]] bool isMoving() const;

    // Worlds draw in world and render target canvases, whose units are the units of the worlds.
    void draw(debug::DebugDrawClient target) override;

    // Drops the worlds that are gone or destroyed.
    void pruneWorlds();

    core::JobSystem* jobs = nullptr;
    BackendRegistry2D backends;
    WorldSettings2D defaults;
    CollisionCategories2D categories;
    std::vector<std::weak_ptr<World2D>> worlds;
    HaylenObject drawingsObject{};
    debug::DrawingsClient drawings;
    HaylenHandle drawer = 0;
};

} // namespace haylen::physics2d
