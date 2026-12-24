#pragma once

#include <variant>

#include "2d/physics/ServiceTypes2D.hpp"
#include "haylen/2d/physics/Character2D.hpp"
#include "haylen/2d/physics/CharacterMotion2DClient.hpp"
#include "haylen/2d/physics/Characters2DProvider.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Vec2.hpp"
#include "physics/HelperHandles.hpp"
#include "physics/OwnedHelpers.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::physics2d {

class Bodies2DService;
class Worlds2DService;

// The provider of `haylen.physics2d.Characters2D`, which makes the characters of plugins in the 2D worlds, finds those that scripts and C++ made, moves them and tells what they touch. It keeps each character that a plugin made until the plugin releases it, its owner ends or its world ends.
class Characters2DService final : public Characters2DProvider {
  public:
    Characters2DService(Worlds2DService& made, Bodies2DService& held) noexcept;

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Destroys the characters of plugins and forgets the others once the plugin stops.
    void stop();

    [[nodiscard]] Simulation2DClient::CharacterOptions getDefaultOptions() noexcept override;
    [[nodiscard]] HaylenHandle create(HaylenHandle world, HaylenOwner owner, const Simulation2DClient::CharacterOptions& options) override;
    void release(HaylenHandle character) override;
    void listCharacters(HaylenHandle world, HaylenSink sink) override;
    [[nodiscard]] HaylenHandle findOfBody(HaylenHandle world, HaylenHandle body) override;
    [[nodiscard]] math::Vec2 move(HaylenHandle character, math::Vec2 delta) override;
    [[nodiscard]] math::Vec2 clip(HaylenHandle character, math::Vec2 velocity) override;
    void dropThrough(HaylenHandle character, float seconds) override;
    void setPosition(HaylenHandle character, math::Vec2 position) override;
    [[nodiscard]] CharacterMotion2DClient::State getState(HaylenHandle character) override;
    [[nodiscard]] CharacterMotion2DClient::Ground getGround(HaylenHandle character) override;
    [[nodiscard]] HaylenHandle getBody(HaylenHandle character) override;
    void configure(HaylenHandle character, const CharacterMotion2DClient::Options& options) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle character) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance) override;

  private:
    // A character, in the form of the helpers that several classes make.
    using Character = std::variant<Character2D*>;

    // Returns a character that lives. Throws as `physics::HelperHandles::require` does.
    [[nodiscard]] Character2D& require(HaylenHandle character) const;

    Worlds2DService& worlds;
    Bodies2DService& bodies;
    core::Engine* engine = nullptr;
    physics::HelperHandles<ServiceTypes2D, Character> characters;
    physics::OwnedHelpers owned;
};

} // namespace haylen::physics2d
