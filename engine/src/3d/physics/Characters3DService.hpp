#pragma once

#include <utility>
#include <variant>

#include "3d/physics/ServiceTypes3D.hpp"
#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/3d/physics/CharacterMotion3DClient.hpp"
#include "haylen/3d/physics/Characters3DClient.hpp"
#include "haylen/3d/physics/Characters3DProvider.hpp"
#include "haylen/3d/physics/RigidCharacter3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Vec3.hpp"
#include "physics/WorldObjects.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::physics3d {

class Shapes3DService;
class Worlds3DService;

// The provider of `haylen.physics3d.Characters3D`, which makes the characters of plugins in the 3D worlds, gives them their velocity and tells what they stand on. It keeps each `Character3D` and `RigidCharacter3D` until the plugin releases it, its owner ends or its world ends.
class Characters3DService final : public Characters3DProvider {
  public:
    Characters3DService(Worlds3DService& made, Shapes3DService& lender) noexcept;

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every character once the plugin stops.
    void stop();

    [[nodiscard]] Characters3DClient::Options getDefaultOptions() noexcept override;
    [[nodiscard]] Characters3DClient::RigidOptions getDefaultRigidOptions() noexcept override;
    [[nodiscard]] HaylenHandle create(HaylenHandle world, HaylenOwner owner, const Characters3DClient::Options& options) override;
    [[nodiscard]] HaylenHandle createRigid(HaylenHandle world, HaylenOwner owner, const Characters3DClient::RigidOptions& options) override;
    void release(HaylenHandle character) override;
    [[nodiscard]] bool isRigid(HaylenHandle character) override;
    [[nodiscard]] math::Vec3 getVelocity(HaylenHandle character) override;
    void setVelocity(HaylenHandle character, math::Vec3 velocity) override;
    void update(HaylenHandle character, float seconds) override;
    [[nodiscard]] BodyTransform3D getTransform(HaylenHandle character) override;
    void setTransform(HaylenHandle character, const BodyTransform3D& transform) override;
    [[nodiscard]] CharacterMotion3DClient::Ground getGround(HaylenHandle character) override;
    [[nodiscard]] bool setShape(HaylenHandle character, HaylenHandle shape) override;
    [[nodiscard]] HaylenHandle getBody(HaylenHandle character) override;
    void configure(HaylenHandle character, const Characters3DClient::Options& options) override;
    void configureRigid(HaylenHandle character, const Characters3DClient::RigidSettings& options) override;

  private:
    // A character of one of the two kinds, which share most of their functions.
    struct Held {
        std::variant<Character3D, RigidCharacter3D> character;

        template <typename Kind, typename Options> Held(std::in_place_type_t<Kind> kind, World& world, Options options) : character(kind, world, std::move(options)) {}

        [[nodiscard]] bool isValid() const noexcept {
            return std::visit([](const auto& known) { return known.isValid(); }, character);
        }
    };

    template <typename Kind, typename Options> [[nodiscard]] HaylenHandle keep(HaylenHandle world, HaylenOwner owner, Options options);

    // Runs a call on the character of either kind.
    template <typename Call> auto visit(HaylenHandle character, Call call) const;

    // Return the character of the handle as one that walks by its own rules, or as a rigid one. Throw `core::ContractError` with `HAYLEN_RESULT_INVALID` for a character of the other kind.
    [[nodiscard]] Character3D& requireWalking(HaylenHandle character) const;
    [[nodiscard]] RigidCharacter3D& requireRigid(HaylenHandle character) const;

    // Copies the options that a character takes both as it is made and while it lives.
    static void apply(const Characters3DClient::Options& options, Character3D::Options& target) noexcept;

    Worlds3DService& worlds;
    Shapes3DService& shapes;
    core::Engine* engine = nullptr;
    physics::WorldObjects<ServiceTypes3D, Held> characters;
};

} // namespace haylen::physics3d
