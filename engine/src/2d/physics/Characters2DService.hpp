#pragma once

#include <variant>
#include <vector>

#include "2d/physics/ServiceTypes2D.hpp"
#include "haylen/2d/physics/Character2D.hpp"
#include "haylen/2d/physics/CharacterMotion2DClient.hpp"
#include "haylen/2d/physics/Characters2DClient.hpp"
#include "haylen/2d/physics/Characters2DProvider.hpp"
#include "haylen/2d/physics/RigidCharacter2D.hpp"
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
class Shapes2DService;
class Worlds2DService;

// The provider of `haylen.physics2d.Characters2D`, which makes the characters of plugins in the 2D worlds, finds those that scripts and C++ made, moves them and tells what they touch. It keeps each character that a plugin made until the plugin releases it, its owner ends or its world ends.
class Characters2DService final : public Characters2DProvider {
  public:
    Characters2DService(Worlds2DService& made, Bodies2DService& held, Shapes2DService& lender) noexcept;

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Destroys the characters of plugins and forgets the others once the plugin stops.
    void stop();

    [[nodiscard]] Simulation2DClient::CharacterOptions getDefaultOptions() noexcept override;
    [[nodiscard]] Characters2DClient::RigidOptions getDefaultRigidOptions() noexcept override;
    [[nodiscard]] HaylenHandle create(HaylenHandle world, HaylenOwner owner, const Simulation2DClient::CharacterOptions& options) override;
    [[nodiscard]] HaylenHandle createRigid(HaylenHandle world, HaylenOwner owner, const Characters2DClient::RigidOptions& options) override;
    void release(HaylenHandle character) override;
    void listCharacters(HaylenHandle world, HaylenSink sink) override;
    [[nodiscard]] HaylenHandle findOfBody(HaylenHandle world, HaylenHandle body) override;
    [[nodiscard]] bool isRigid(HaylenHandle character) override;
    [[nodiscard]] math::Vec2 move(HaylenHandle character, math::Vec2 delta) override;
    [[nodiscard]] math::Vec2 clip(HaylenHandle character, math::Vec2 velocity) override;
    void dropThrough(HaylenHandle character, float seconds) override;
    [[nodiscard]] math::Vec2 getVelocity(HaylenHandle character) override;
    void setVelocity(HaylenHandle character, math::Vec2 velocity) override;
    void setPosition(HaylenHandle character, math::Vec2 position) override;
    [[nodiscard]] CharacterMotion2DClient::State getState(HaylenHandle character) override;
    [[nodiscard]] CharacterMotion2DClient::Ground getGround(HaylenHandle character) override;
    [[nodiscard]] bool switchShape(HaylenHandle character, HaylenHandle shape) override;
    [[nodiscard]] HaylenHandle getBody(HaylenHandle character) override;
    void configure(HaylenHandle character, const CharacterMotion2DClient::Options& options) override;
    void configureRigid(HaylenHandle character, const Characters2DClient::RigidSettings& options) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle character) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance) override;

  private:
    // A character of one of the two kinds.
    using Character = std::variant<Character2D*, RigidCharacter2D*>;

    template <typename Kind, typename Options> [[nodiscard]] HaylenHandle keep(HaylenHandle world, HaylenOwner owner, const Options& options);

    // Returns the characters of the world, those that walk first.
    [[nodiscard]] static std::vector<Character> collect(const PhysicsWorld2D& world);

    // Runs a call on the character of either kind.
    template <typename Call> auto visit(HaylenHandle character, Call call) const;

    // Return the character of the handle as one that walks, or as a rigid one. Throw `core::ContractError` with `HAYLEN_RESULT_INVALID` for a character of the other kind.
    [[nodiscard]] Character2D& requireWalking(HaylenHandle character) const;
    [[nodiscard]] RigidCharacter2D& requireRigid(HaylenHandle character) const;

    Worlds2DService& worlds;
    Bodies2DService& bodies;
    Shapes2DService& shapes;
    core::Engine* engine = nullptr;
    physics::HelperHandles<ServiceTypes2D, Character> characters;
    physics::OwnedHelpers owned;
};

} // namespace haylen::physics2d
