// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `3f72b904a2b50ff079a08790bfe399d0e2122e2f3a89eed0c739a6b3bde46c00`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/CharacterMotion3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The client of the service `haylen.physics3d.Characters3D`, which calls the table of its provider. The characters that walk through the 3D worlds, of two kinds, which plugins make and move, whoever made them: a plugin, a script or C++. A character walks by its own rules at the velocity that a plugin gives it: it climbs slopes and stairs, sticks to the floor, rides what it stands on and pushes bodies, and every step of its world moves it. A rigid character is a dynamic body that keeps upright, which the solver moves and pushes as any other body. A character that a plugin made goes when the plugin releases it, when its owner ends or when its world ends, and the handle of a character that is gone fails with `stale`. A function that the kind of a character lacks fails with `invalid`.
class Characters3DClient final {
  public:
    // A new character, whose every option counts as it is.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_CHARACTERS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Characters3D.Options";

        HaylenHandle shape{};
        haylen::math::Vec3 position{};
        haylen::math::Quat rotation{};
        haylen::math::Vec3 up{};
        float maxSlopeAngle{};
        float stepHeight{};
        float floorDistance{};
        float mass{};
        float strength{};
        float padding{};
        float recoverySpeed{};
        float predictiveDistance{};
        bool gravity{};
        std::uint32_t category{};
        std::uint32_t mask{};
        bool innerBody{};
        HaylenHandle innerShape{};
        bool enabled{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DCharacters3DOptions toC(const Options& value) noexcept {
            HaylenPhysics3DCharacters3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shape = value.shape;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.up = haylen::core::ContractValues::toC(value.up);
            result.maxSlopeAngle = value.maxSlopeAngle;
            result.stepHeight = value.stepHeight;
            result.floorDistance = value.floorDistance;
            result.mass = value.mass;
            result.strength = value.strength;
            result.padding = value.padding;
            result.recoverySpeed = value.recoverySpeed;
            result.predictiveDistance = value.predictiveDistance;
            result.gravity = value.gravity;
            result.category = value.category;
            result.mask = value.mask;
            result.innerBody = value.innerBody;
            result.innerShape = value.innerShape;
            result.enabled = value.enabled;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPhysics3DCharacters3DOptions& value) noexcept {
            Options result;
            result.shape = value.shape;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.up = haylen::core::ContractValues::fromC(value.up);
            result.maxSlopeAngle = value.maxSlopeAngle;
            result.stepHeight = value.stepHeight;
            result.floorDistance = value.floorDistance;
            result.mass = value.mass;
            result.strength = value.strength;
            result.padding = value.padding;
            result.recoverySpeed = value.recoverySpeed;
            result.predictiveDistance = value.predictiveDistance;
            result.gravity = value.gravity;
            result.category = value.category;
            result.mask = value.mask;
            result.innerBody = value.innerBody;
            result.innerShape = value.innerShape;
            result.enabled = value.enabled;
            result.next = value.header.next;
            return result;
        }
    };

    // A new rigid character, whose every option counts as it is.
    struct RigidOptions {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_CHARACTERS3D_RIGID_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Characters3D.RigidOptions";

        HaylenHandle shape{};
        haylen::math::Vec3 position{};
        haylen::math::Quat rotation{};
        haylen::math::Vec3 up{};
        float maxSlopeAngle{};
        float mass{};
        float friction{};
        float gravityScale{};
        std::uint32_t category{};
        std::uint32_t mask{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DCharacters3DRigidOptions toC(const RigidOptions& value) noexcept {
            HaylenPhysics3DCharacters3DRigidOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shape = value.shape;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.up = haylen::core::ContractValues::toC(value.up);
            result.maxSlopeAngle = value.maxSlopeAngle;
            result.mass = value.mass;
            result.friction = value.friction;
            result.gravityScale = value.gravityScale;
            result.category = value.category;
            result.mask = value.mask;
            return result;
        }
        [[nodiscard]] static RigidOptions fromC(const HaylenPhysics3DCharacters3DRigidOptions& value) noexcept {
            RigidOptions result;
            result.shape = value.shape;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.up = haylen::core::ContractValues::fromC(value.up);
            result.maxSlopeAngle = value.maxSlopeAngle;
            result.mass = value.mass;
            result.friction = value.friction;
            result.gravityScale = value.gravityScale;
            result.category = value.category;
            result.mask = value.mask;
            result.next = value.header.next;
            return result;
        }
    };

    // The settings of a rigid character that change while it lives, while the others are those of its body.
    struct RigidSettings {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_CHARACTERS3D_RIGID_SETTINGS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Characters3D.RigidSettings";

        haylen::math::Vec3 up{};
        float maxSlopeAngle{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DCharacters3DRigidSettings toC(const RigidSettings& value) noexcept {
            HaylenPhysics3DCharacters3DRigidSettings result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.up = haylen::core::ContractValues::toC(value.up);
            result.maxSlopeAngle = value.maxSlopeAngle;
            return result;
        }
        [[nodiscard]] static RigidSettings fromC(const HaylenPhysics3DCharacters3DRigidSettings& value) noexcept {
            RigidSettings result;
            result.up = haylen::core::ContractValues::fromC(value.up);
            result.maxSlopeAngle = value.maxSlopeAngle;
            result.next = value.header.next;
            return result;
        }
    };

    // A character of a world.
    struct CharacterEntry {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_CHARACTERS3D_CHARACTER_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Characters3D.CharacterEntry";

        HaylenHandle character{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DCharacters3DCharacterEntry toC(const CharacterEntry& value) noexcept {
            HaylenPhysics3DCharacters3DCharacterEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.character = value.character;
            return result;
        }
        [[nodiscard]] static CharacterEntry fromC(const HaylenPhysics3DCharacters3DCharacterEntry& value) noexcept {
            CharacterEntry result;
            result.character = value.character;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics3d.Characters3D";

    Characters3DClient() = default;
    explicit Characters3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DCharacters3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Characters3DClient::Options getDefaultOptions() const noexcept {
        HaylenPhysics3DCharacters3DOptions result{};
        table->getDefaultOptions(self, &result);
        return Characters3DClient::Options::fromC(result);
    }

    [[nodiscard]] Characters3DClient::RigidOptions getDefaultRigidOptions() const noexcept {
        HaylenPhysics3DCharacters3DRigidOptions result{};
        table->getDefaultRigidOptions(self, &result);
        return Characters3DClient::RigidOptions::fromC(result);
    }

    [[nodiscard]] HaylenHandle create(HaylenHandle world, HaylenOwner owner, const Characters3DClient::Options& options) const {
        const HaylenPhysics3DCharacters3DOptions optionsValue = Characters3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, world, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] HaylenHandle createRigid(HaylenHandle world, HaylenOwner owner, const Characters3DClient::RigidOptions& options) const {
        const HaylenPhysics3DCharacters3DRigidOptions optionsValue = Characters3DClient::RigidOptions::toC(options);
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

    [[nodiscard]] haylen::math::Vec3 getVelocity(HaylenHandle character) const {
        HaylenVec3 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getVelocity(self, character, &result, failure.getError());
        failure.check(code, kName, "getVelocity");
        return haylen::core::ContractValues::fromC(result);
    }

    void setVelocity(HaylenHandle character, haylen::math::Vec3 velocity) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setVelocity(self, character, haylen::core::ContractValues::toC(velocity), failure.getError());
        failure.check(code, kName, "setVelocity");
    }

    void update(HaylenHandle character, float seconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, character, seconds, failure.getError());
        failure.check(code, kName, "update");
    }

    [[nodiscard]] BodyTransform3D getTransform(HaylenHandle character) const {
        HaylenPhysics3DBodyTransform3D result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTransform(self, character, &result, failure.getError());
        failure.check(code, kName, "getTransform");
        return BodyTransform3D::fromC(result);
    }

    void setTransform(HaylenHandle character, const BodyTransform3D& transform) const {
        const HaylenPhysics3DBodyTransform3D transformValue = BodyTransform3D::toC(transform);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTransform(self, character, &transformValue, failure.getError());
        failure.check(code, kName, "setTransform");
    }

    [[nodiscard]] CharacterMotion3DClient::Ground getGround(HaylenHandle character) const {
        HaylenPhysics3DCharacterMotion3DGround result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getGround(self, character, &result, failure.getError());
        failure.check(code, kName, "getGround");
        return CharacterMotion3DClient::Ground::fromC(result);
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

    void configure(HaylenHandle character, const Characters3DClient::Options& options) const {
        const HaylenPhysics3DCharacters3DOptions optionsValue = Characters3DClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->configure(self, character, &optionsValue, failure.getError());
        failure.check(code, kName, "configure");
    }

    void configureRigid(HaylenHandle character, const Characters3DClient::RigidSettings& options) const {
        const HaylenPhysics3DCharacters3DRigidSettings optionsValue = Characters3DClient::RigidSettings::toC(options);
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
    const HaylenPhysics3DCharacters3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d
