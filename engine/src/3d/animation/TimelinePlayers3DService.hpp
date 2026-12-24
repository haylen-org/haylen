#pragma once

#include <cstdint>

#include "core/SharedEntries.hpp"
#include "haylen/3d/animation/TimelinePlayer3D.hpp"
#include "haylen/3d/animation/TimelinePlayers3DClient.hpp"
#include "haylen/3d/animation/TimelinePlayers3DProvider.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class Engine;
}

namespace haylen::animation3d {

class Animation3DPlugin;

// The provider of `haylen.animation3d.TimelinePlayers3D`, which plays timelines for plugins and keeps their players by their handles until they are released or their owners end. A listener of a player may release it, so each call that moves one holds it.
class TimelinePlayers3DService final : public TimelinePlayers3DProvider {
  public:
    // Takes the plugin, which follows the players while they move and outlives the service.
    explicit TimelinePlayers3DService(Animation3DPlugin& animationPlugin) noexcept;

    // Takes the engine, whose kernel holds the owners of the handles and of the listeners, once the plugin starts.
    void start(core::Engine& owner) noexcept;
    void stop();

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const TimelinePlayers3DClient::Options& options) override;
    void play(HaylenHandle player) override;
    void pause(HaylenHandle player) override;
    void stop(HaylenHandle player) override;
    void setTime(HaylenHandle player, float time) override;
    void setSpeed(HaylenHandle player, float speed) override;
    void setLoop(HaylenHandle player, animation::Loop loop) override;
    void update(HaylenHandle player, float deltaSeconds) override;
    [[nodiscard]] TimelinePlayers3DClient::State getState(HaylenHandle player) override;
    void listen(HaylenHandle player, TimelinePlayers3DClient::Event event, HaylenCallback heard, HaylenOwner owner) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle player) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle player) override;

  private:
    // Returns the key of a camera node, or 0 for no camera and for one that is gone.
    [[nodiscard]] static std::uint64_t toKey(const nodes3d::Node3D& camera) noexcept;

    Animation3DPlugin& plugin;
    core::Engine* engine = nullptr;
    core::SharedEntries<TimelinePlayer3D> players{"timeline player"};
};

} // namespace haylen::animation3d
