#pragma once

#include "2d/physics/ServiceTypes2D.hpp"
#include "haylen/2d/physics/Character2D.hpp"
#include "haylen/2d/physics/CharacterMotion2DClient.hpp"
#include "haylen/2d/physics/Characters2DProvider.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Vec2.hpp"
#include "physics/WorldObjects.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::physics2d {

class Worlds2DService;

// The provider of `haylen.physics2d.Characters2D`, which makes the characters of plugins in the 2D worlds, moves them and tells what they touch. It keeps each `Character2D` until the plugin releases it, its owner ends or its world ends.
class Characters2DService final : public Characters2DProvider {
  public:
    explicit Characters2DService(Worlds2DService& made) noexcept;

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every character once the plugin stops.
    void stop() noexcept;

    [[nodiscard]] Simulation2DClient::CharacterOptions getDefaultOptions() noexcept override;
    [[nodiscard]] HaylenHandle create(HaylenHandle world, HaylenOwner owner, const Simulation2DClient::CharacterOptions& options) override;
    void release(HaylenHandle character) override;
    [[nodiscard]] math::Vec2 move(HaylenHandle character, math::Vec2 delta) override;
    [[nodiscard]] math::Vec2 clip(HaylenHandle character, math::Vec2 velocity) override;
    void dropThrough(HaylenHandle character, float seconds) override;
    void setPosition(HaylenHandle character, math::Vec2 position) override;
    [[nodiscard]] CharacterMotion2DClient::State getState(HaylenHandle character) override;
    [[nodiscard]] CharacterMotion2DClient::Ground getGround(HaylenHandle character) override;
    [[nodiscard]] HaylenHandle getBody(HaylenHandle character) override;
    void configure(HaylenHandle character, const CharacterMotion2DClient::Options& options) override;

  private:
    Worlds2DService& worlds;
    core::Engine* engine = nullptr;
    physics::WorldObjects<ServiceTypes2D, Character2D> characters;
};

} // namespace haylen::physics2d
