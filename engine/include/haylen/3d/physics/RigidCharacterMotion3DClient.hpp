// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `40ecae55d5902bb9f53084dc8370a1357b755deaad6aad48c9dbb83dfc850702`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/CharacterMotion3DClient.hpp"
#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The client of the interface `haylen.physics3d.RigidCharacterMotion3D`, which calls the table of its provider. The motion of a rigid character that a simulation made, a dynamic body with its rotation locked.
class RigidCharacterMotion3DClient final {
  public:
    // A new rigid character.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_RIGID_CHARACTER_MOTION3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.RigidCharacterMotion3D.Options";

        Shape3DClient shape{};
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

        [[nodiscard]] static HaylenPhysics3DRigidCharacterMotion3DOptions toC(const Options& value) noexcept {
            HaylenPhysics3DRigidCharacterMotion3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shape = value.shape.getObject();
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
        [[nodiscard]] static Options fromC(const HaylenPhysics3DRigidCharacterMotion3DOptions& value) noexcept {
            Options result;
            result.shape = Shape3DClient(value.shape);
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

    static constexpr std::string_view kName = "haylen.physics3d.RigidCharacterMotion3D";

    RigidCharacterMotion3DClient() = default;
    explicit RigidCharacterMotion3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DRigidCharacterMotion3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->findGround == nullptr) {
            return "the function \"findGround\"";
        }
        if (table->getVelocity == nullptr) {
            return "the function \"getVelocity\"";
        }
        if (table->setVelocity == nullptr) {
            return "the function \"setVelocity\"";
        }
        if (table->getTransform == nullptr) {
            return "the function \"getTransform\"";
        }
        if (table->setTransform == nullptr) {
            return "the function \"setTransform\"";
        }
        if (table->getGround == nullptr) {
            return "the function \"getGround\"";
        }
        if (table->setShape == nullptr) {
            return "the function \"setShape\"";
        }
        if (table->configure == nullptr) {
            return "the function \"configure\"";
        }
        if (table->getBodyId == nullptr) {
            return "the function \"getBodyId\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void findGround() const noexcept {
        table->findGround(self);
    }

    [[nodiscard]] haylen::math::Vec3 getVelocity() const noexcept {
        return haylen::core::ContractValues::fromC(table->getVelocity(self));
    }

    void setVelocity(haylen::math::Vec3 value) const noexcept {
        table->setVelocity(self, haylen::core::ContractValues::toC(value));
    }

    [[nodiscard]] BodyTransform3D getTransform() const noexcept {
        HaylenPhysics3DBodyTransform3D result{};
        table->getTransform(self, &result);
        return BodyTransform3D::fromC(result);
    }

    void setTransform(const BodyTransform3D& value) const {
        const HaylenPhysics3DBodyTransform3D valueValue = BodyTransform3D::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTransform(self, &valueValue, failure.getError());
        failure.check(code, kName, "setTransform");
    }

    [[nodiscard]] CharacterMotion3DClient::Ground getGround() const noexcept {
        HaylenPhysics3DCharacterMotion3DGround result{};
        table->getGround(self, &result);
        return CharacterMotion3DClient::Ground::fromC(result);
    }

    [[nodiscard]] bool setShape(Shape3DClient shape, CharacterMotion3DClient::Fit fit) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setShape(self, shape.getObject(), static_cast<std::uint32_t>(fit), &result, failure.getError());
        failure.check(code, kName, "setShape");
        return result;
    }

    void configure(const RigidCharacterMotion3DClient::Options& options) const {
        const HaylenPhysics3DRigidCharacterMotion3DOptions optionsValue = RigidCharacterMotion3DClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->configure(self, &optionsValue, failure.getError());
        failure.check(code, kName, "configure");
    }

    [[nodiscard]] HaylenHandle getBodyId() const noexcept {
        return table->getBodyId(self);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenPhysics3DRigidCharacterMotion3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d
