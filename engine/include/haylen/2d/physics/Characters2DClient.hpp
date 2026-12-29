// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `0a549e82037223acc38af51e22999516cd41f189cb4f663728d0ab01a7689b74`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/physics/CharacterMotion2DClient.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The client of the service `haylen.physics2d.Characters2D`, which calls the table of its provider. The characters of the 2D worlds, of two kinds, which plugins make and move, whoever made them: a plugin, a script or C++. A character that walks is an upright capsule or a circle that moves by the displacements that a plugin asks for and slides along what it hits. It stands still on slopes it can climb, steps onto ledges, rides the bodies it stands on, pushes dynamic bodies and passes one-way platforms from their closed side. A kinematic body follows it, so rays, sensors and other bodies meet it. A rigid character is a dynamic body that keeps upright, which the solver moves and pushes as any other body. A character that a plugin made goes when the plugin releases it, when its owner ends or when its world ends, and the handle of a character that is gone fails with `stale`. A function that the kind of a character lacks fails with `invalid`. The state of both kinds joins the saved states and the state hash of their world.
class Characters2DClient final {
  public:
    // A new rigid character, whose every option counts as it is.
    struct RigidOptions {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_CHARACTERS2D_RIGID_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Characters2D.RigidOptions";

        HaylenHandle shape{};
        haylen::math::Vec2 position{};
        float maxSlopeAngle{};
        float mass{};
        float friction{};
        float gravityScale{};
        Simulation2DClient::Filter filter{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DCharacters2DRigidOptions toC(const RigidOptions& value) noexcept {
            HaylenPhysics2DCharacters2DRigidOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shape = value.shape;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.maxSlopeAngle = value.maxSlopeAngle;
            result.mass = value.mass;
            result.friction = value.friction;
            result.gravityScale = value.gravityScale;
            result.filter = Simulation2DClient::Filter::toC(value.filter);
            return result;
        }
        [[nodiscard]] static RigidOptions fromC(const HaylenPhysics2DCharacters2DRigidOptions& value) noexcept {
            RigidOptions result;
            result.shape = value.shape;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.maxSlopeAngle = value.maxSlopeAngle;
            result.mass = value.mass;
            result.friction = value.friction;
            result.gravityScale = value.gravityScale;
            result.filter = Simulation2DClient::Filter::fromC(value.filter);
            result.next = value.header.next;
            return result;
        }
    };

    // The settings of a rigid character that change while it lives, while the others are those of its body.
    struct RigidSettings {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_CHARACTERS2D_RIGID_SETTINGS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Characters2D.RigidSettings";

        float maxSlopeAngle{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DCharacters2DRigidSettings toC(const RigidSettings& value) noexcept {
            HaylenPhysics2DCharacters2DRigidSettings result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.maxSlopeAngle = value.maxSlopeAngle;
            return result;
        }
        [[nodiscard]] static RigidSettings fromC(const HaylenPhysics2DCharacters2DRigidSettings& value) noexcept {
            RigidSettings result;
            result.maxSlopeAngle = value.maxSlopeAngle;
            result.next = value.header.next;
            return result;
        }
    };

    // A character of a world.
    struct CharacterEntry {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_CHARACTERS2D_CHARACTER_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Characters2D.CharacterEntry";

        HaylenHandle character{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DCharacters2DCharacterEntry toC(const CharacterEntry& value) noexcept {
            HaylenPhysics2DCharacters2DCharacterEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.character = value.character;
            return result;
        }
        [[nodiscard]] static CharacterEntry fromC(const HaylenPhysics2DCharacters2DCharacterEntry& value) noexcept {
            CharacterEntry result;
            result.character = value.character;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics2d.Characters2D";

    Characters2DClient() = default;
    explicit Characters2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DCharacters2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Simulation2DClient::CharacterOptions getDefaultOptions() const noexcept {
        HaylenPhysics2DSimulation2DCharacterOptions result{};
        table->getDefaultOptions(self, &result);
        return Simulation2DClient::CharacterOptions::fromC(result);
    }

    [[nodiscard]] Characters2DClient::RigidOptions getDefaultRigidOptions() const noexcept {
        HaylenPhysics2DCharacters2DRigidOptions result{};
        table->getDefaultRigidOptions(self, &result);
        return Characters2DClient::RigidOptions::fromC(result);
    }

    [[nodiscard]] HaylenHandle create(HaylenHandle world, HaylenOwner owner, const Simulation2DClient::CharacterOptions& options) const {
        const HaylenPhysics2DSimulation2DCharacterOptions optionsValue = Simulation2DClient::CharacterOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, world, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] HaylenHandle createRigid(HaylenHandle world, HaylenOwner owner, const Characters2DClient::RigidOptions& options) const {
        const HaylenPhysics2DCharacters2DRigidOptions optionsValue = Characters2DClient::RigidOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createRigid(self, world, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createRigid");
        return result;
    }

    void release(HaylenHandle character) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, character, failure.getError());
        failure.check(code, kName, "release");
    }

    void listCharacters(HaylenHandle world, HaylenSink characters) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listCharacters(self, world, characters, failure.getError());
        failure.check(code, kName, "listCharacters");
    }

    [[nodiscard]] HaylenHandle findOfBody(HaylenHandle world, HaylenHandle body) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findOfBody(self, world, body, &result, failure.getError());
        failure.check(code, kName, "findOfBody");
        return result;
    }

    [[nodiscard]] bool isRigid(HaylenHandle character) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isRigid(self, character, &result, failure.getError());
        failure.check(code, kName, "isRigid");
        return result;
    }

    [[nodiscard]] haylen::math::Vec2 move(HaylenHandle character, haylen::math::Vec2 delta) const {
        HaylenVec2 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->move(self, character, haylen::core::ContractValues::toC(delta), &result, failure.getError());
        failure.check(code, kName, "move");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] haylen::math::Vec2 clip(HaylenHandle character, haylen::math::Vec2 velocity) const {
        HaylenVec2 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clip(self, character, haylen::core::ContractValues::toC(velocity), &result, failure.getError());
        failure.check(code, kName, "clip");
        return haylen::core::ContractValues::fromC(result);
    }

    void dropThrough(HaylenHandle character, float seconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->dropThrough(self, character, seconds, failure.getError());
        failure.check(code, kName, "dropThrough");
    }

    [[nodiscard]] haylen::math::Vec2 getVelocity(HaylenHandle character) const {
        HaylenVec2 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getVelocity(self, character, &result, failure.getError());
        failure.check(code, kName, "getVelocity");
        return haylen::core::ContractValues::fromC(result);
    }

    void setVelocity(HaylenHandle character, haylen::math::Vec2 velocity) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setVelocity(self, character, haylen::core::ContractValues::toC(velocity), failure.getError());
        failure.check(code, kName, "setVelocity");
    }

    void setPosition(HaylenHandle character, haylen::math::Vec2 position) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPosition(self, character, haylen::core::ContractValues::toC(position), failure.getError());
        failure.check(code, kName, "setPosition");
    }

    [[nodiscard]] CharacterMotion2DClient::State getState(HaylenHandle character) const {
        HaylenPhysics2DCharacterMotion2DState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getState(self, character, &result, failure.getError());
        failure.check(code, kName, "getState");
        return CharacterMotion2DClient::State::fromC(result);
    }

    [[nodiscard]] CharacterMotion2DClient::Ground getGround(HaylenHandle character) const {
        HaylenPhysics2DCharacterMotion2DGround result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getGround(self, character, &result, failure.getError());
        failure.check(code, kName, "getGround");
        return CharacterMotion2DClient::Ground::fromC(result);
    }

    [[nodiscard]] bool switchShape(HaylenHandle character, HaylenHandle shape) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->switchShape(self, character, shape, &result, failure.getError());
        failure.check(code, kName, "switchShape");
        return result;
    }

    [[nodiscard]] HaylenHandle getBody(HaylenHandle character) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBody(self, character, &result, failure.getError());
        failure.check(code, kName, "getBody");
        return result;
    }

    void configure(HaylenHandle character, const CharacterMotion2DClient::Options& options) const {
        const HaylenPhysics2DCharacterMotion2DOptions optionsValue = CharacterMotion2DClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->configure(self, character, &optionsValue, failure.getError());
        failure.check(code, kName, "configure");
    }

    void configureRigid(HaylenHandle character, const Characters2DClient::RigidSettings& options) const {
        const HaylenPhysics2DCharacters2DRigidSettings optionsValue = Characters2DClient::RigidSettings::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->configureRigid(self, character, &optionsValue, failure.getError());
        failure.check(code, kName, "configureRigid");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle character) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, character, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return result;
    }

  private:
    const HaylenPhysics2DCharacters2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d
