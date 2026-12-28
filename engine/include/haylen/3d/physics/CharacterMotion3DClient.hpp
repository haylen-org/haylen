// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `59788be246e863570ad84c112edc0b41aecff2b0bf78204599b2b038f7c929a5`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The client of the interface `haylen.physics3d.CharacterMotion3D`, which calls the table of its provider. The motion of a character that a simulation made, which walks on the bodies of its world by its own rules.
class CharacterMotion3DClient final {
  public:
    // Where a character stands.
    enum class GroundState : std::uint32_t {
        OnGround,
        OnSteepGround,
        NotSupported,
        InAir,
    };

    // Whether a new shape needs room.
    enum class Fit : std::uint32_t {
        Checked,
        Forced,
    };

    // The motion of one step.
    struct Move {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_CHARACTER_MOTION3D_MOVE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.CharacterMotion3D.Move";

        haylen::math::Vec3 velocity{};
        haylen::math::Vec3 gravity{};
        float deltaSeconds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DCharacterMotion3DMove toC(const Move& value) noexcept {
            HaylenPhysics3DCharacterMotion3DMove result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.velocity = haylen::core::ContractValues::toC(value.velocity);
            result.gravity = haylen::core::ContractValues::toC(value.gravity);
            result.deltaSeconds = value.deltaSeconds;
            return result;
        }
        [[nodiscard]] static Move fromC(const HaylenPhysics3DCharacterMotion3DMove& value) noexcept {
            Move result;
            result.velocity = haylen::core::ContractValues::fromC(value.velocity);
            result.gravity = haylen::core::ContractValues::fromC(value.gravity);
            result.deltaSeconds = value.deltaSeconds;
            result.next = value.header.next;
            return result;
        }
    };

    // The ground under a character.
    struct Ground {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_CHARACTER_MOTION3D_GROUND_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.CharacterMotion3D.Ground";

        CharacterMotion3DClient::GroundState state{};
        haylen::math::Vec3 position{};
        haylen::math::Vec3 normal{};
        haylen::math::Vec3 velocity{};
        HaylenHandle body{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DCharacterMotion3DGround toC(const Ground& value) noexcept {
            HaylenPhysics3DCharacterMotion3DGround result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.state = static_cast<std::uint32_t>(value.state);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.velocity = haylen::core::ContractValues::toC(value.velocity);
            result.body = value.body;
            return result;
        }
        [[nodiscard]] static Ground fromC(const HaylenPhysics3DCharacterMotion3DGround& value) noexcept {
            Ground result;
            result.state = static_cast<CharacterMotion3DClient::GroundState>(value.state);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.velocity = haylen::core::ContractValues::fromC(value.velocity);
            result.body = value.body;
            result.next = value.header.next;
            return result;
        }
    };

    // A new character.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_CHARACTER_MOTION3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.CharacterMotion3D.Options";

        Shape3DClient shape{};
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
        Shape3DClient innerShape{};
        bool enabled{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DCharacterMotion3DOptions toC(const Options& value) noexcept {
            HaylenPhysics3DCharacterMotion3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shape = value.shape.getObject();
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
            result.innerShape = value.innerShape.getObject();
            result.enabled = value.enabled;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPhysics3DCharacterMotion3DOptions& value) noexcept {
            Options result;
            result.shape = Shape3DClient(value.shape);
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
            result.innerShape = Shape3DClient(value.innerShape);
            result.enabled = value.enabled;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics3d.CharacterMotion3D";

    CharacterMotion3DClient() = default;
    explicit CharacterMotion3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DCharacterMotion3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->move == nullptr) {
            return "the function \"move\"";
        }
        if (table->refreshGround == nullptr) {
            return "the function \"refreshGround\"";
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

    [[nodiscard]] haylen::math::Vec3 move(const CharacterMotion3DClient::Move& motion) const {
        const HaylenPhysics3DCharacterMotion3DMove motionValue = CharacterMotion3DClient::Move::toC(motion);
        HaylenVec3 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->move(self, &motionValue, &result, failure.getError());
        failure.check(code, kName, "move");
        return haylen::core::ContractValues::fromC(result);
    }

    void refreshGround() const noexcept {
        table->refreshGround(self);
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

    void configure(const CharacterMotion3DClient::Options& options) const {
        const HaylenPhysics3DCharacterMotion3DOptions optionsValue = CharacterMotion3DClient::Options::toC(options);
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
    const HaylenPhysics3DCharacterMotion3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::CharacterMotion3DClient::GroundState> : EnumTable<haylen::physics3d::CharacterMotion3DClient::GroundState> {
    static constexpr std::array<Entry, 4> kNames{{{"onGround", Value::OnGround}, {"onSteepGround", Value::OnSteepGround}, {"notSupported", Value::NotSupported}, {"inAir", Value::InAir}}};
};

template <> struct EnumNames<haylen::physics3d::CharacterMotion3DClient::Fit> : EnumTable<haylen::physics3d::CharacterMotion3DClient::Fit> {
    static constexpr std::array<Entry, 2> kNames{{{"checked", Value::Checked}, {"forced", Value::Forced}}};
};

} // namespace haylen::core
