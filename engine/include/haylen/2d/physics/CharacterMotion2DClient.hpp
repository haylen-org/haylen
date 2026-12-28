// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `0ea6820be8bfa64ad5af53bc91b888826b98a730f9b81af3929625e708efa75a`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The client of the interface `haylen.physics2d.CharacterMotion2D`, which calls the table of its provider. The motion of a character, which a simulation makes around the kinematic body that follows it. The character checks every value before it reaches the motion and calls it on the thread that steps the world, between steps and only while its body lives.
class CharacterMotion2DClient final {
  public:
    // What a character stands on.
    enum class GroundState : std::uint32_t {
        OnGround,
        OnSteepGround,
        InAir,
    };

    // Whether a new shape needs room.
    enum class Fit : std::uint32_t {
        Checked,
        Forced,
    };

    // Where the character stands after a move or a teleport, and what it touches.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_CHARACTER_MOTION2D_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.CharacterMotion2D.State";

        haylen::math::Vec2 position{};
        bool grounded{};
        bool onWall{};
        bool onCeiling{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DCharacterMotion2DState toC(const State& value) noexcept {
            HaylenPhysics2DCharacterMotion2DState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.grounded = value.grounded;
            result.onWall = value.onWall;
            result.onCeiling = value.onCeiling;
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenPhysics2DCharacterMotion2DState& value) noexcept {
            State result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.grounded = value.grounded;
            result.onWall = value.onWall;
            result.onCeiling = value.onCeiling;
            result.next = value.header.next;
            return result;
        }
    };

    // The ground under the feet.
    struct Ground {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_CHARACTER_MOTION2D_GROUND_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.CharacterMotion2D.Ground";

        CharacterMotion2DClient::GroundState state{};
        haylen::math::Vec2 position{};
        haylen::math::Vec2 normal{};
        haylen::math::Vec2 velocity{};
        HaylenHandle body{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DCharacterMotion2DGround toC(const Ground& value) noexcept {
            HaylenPhysics2DCharacterMotion2DGround result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.state = static_cast<std::uint32_t>(value.state);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.velocity = haylen::core::ContractValues::toC(value.velocity);
            result.body = value.body;
            return result;
        }
        [[nodiscard]] static Ground fromC(const HaylenPhysics2DCharacterMotion2DGround& value) noexcept {
            Ground result;
            result.state = static_cast<CharacterMotion2DClient::GroundState>(value.state);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.velocity = haylen::core::ContractValues::fromC(value.velocity);
            result.body = value.body;
            result.next = value.header.next;
            return result;
        }
    };

    // The settings of a character that change while it lives.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_CHARACTER_MOTION2D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.CharacterMotion2D.Options";

        float maxSlopeAngle{};
        float floorDistance{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DCharacterMotion2DOptions toC(const Options& value) noexcept {
            HaylenPhysics2DCharacterMotion2DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.maxSlopeAngle = value.maxSlopeAngle;
            result.floorDistance = value.floorDistance;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPhysics2DCharacterMotion2DOptions& value) noexcept {
            Options result;
            result.maxSlopeAngle = value.maxSlopeAngle;
            result.floorDistance = value.floorDistance;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics2d.CharacterMotion2D";

    CharacterMotion2DClient() = default;
    explicit CharacterMotion2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DCharacterMotion2DTable*>(object.table)), self(object.self) {}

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
        if (table->setPosition == nullptr) {
            return "the function \"setPosition\"";
        }
        if (table->setShape == nullptr) {
            return "the function \"setShape\"";
        }
        if (table->clip == nullptr) {
            return "the function \"clip\"";
        }
        if (table->leaveGround == nullptr) {
            return "the function \"leaveGround\"";
        }
        if (table->getGround == nullptr) {
            return "the function \"getGround\"";
        }
        if (table->configure == nullptr) {
            return "the function \"configure\"";
        }
        if (table->saveState == nullptr) {
            return "the function \"saveState\"";
        }
        if (table->restoreState == nullptr) {
            return "the function \"restoreState\"";
        }
        if (table->hashState == nullptr) {
            return "the function \"hashState\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] CharacterMotion2DClient::State move(haylen::math::Vec2 delta) const noexcept {
        HaylenPhysics2DCharacterMotion2DState result{};
        table->move(self, haylen::core::ContractValues::toC(delta), &result);
        return CharacterMotion2DClient::State::fromC(result);
    }

    [[nodiscard]] CharacterMotion2DClient::State setPosition(haylen::math::Vec2 value) const noexcept {
        HaylenPhysics2DCharacterMotion2DState result{};
        table->setPosition(self, haylen::core::ContractValues::toC(value), &result);
        return CharacterMotion2DClient::State::fromC(result);
    }

    [[nodiscard]] bool setShape(HaylenHandle shape, CharacterMotion2DClient::Fit fit) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setShape(self, shape, static_cast<std::uint32_t>(fit), &result, failure.getError());
        failure.check(code, kName, "setShape");
        return result;
    }

    [[nodiscard]] haylen::math::Vec2 clip(haylen::math::Vec2 velocity) const noexcept {
        return haylen::core::ContractValues::fromC(table->clip(self, haylen::core::ContractValues::toC(velocity)));
    }

    void leaveGround() const noexcept {
        table->leaveGround(self);
    }

    [[nodiscard]] CharacterMotion2DClient::Ground getGround() const noexcept {
        HaylenPhysics2DCharacterMotion2DGround result{};
        table->getGround(self, &result);
        return CharacterMotion2DClient::Ground::fromC(result);
    }

    void configure(const CharacterMotion2DClient::Options& options) const {
        const HaylenPhysics2DCharacterMotion2DOptions optionsValue = CharacterMotion2DClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->configure(self, &optionsValue, failure.getError());
        failure.check(code, kName, "configure");
    }

    void saveState(HaylenSink bytes) const noexcept {
        table->saveState(self, bytes);
    }

    [[nodiscard]] std::uint64_t restoreState(std::span<const std::byte> state) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->restoreState(self, haylen::core::ContractValues::toC(state), &result, failure.getError());
        failure.check(code, kName, "restoreState");
        return result;
    }

    [[nodiscard]] std::uint64_t hashState(std::uint64_t hash) const noexcept {
        return table->hashState(self, hash);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenPhysics2DCharacterMotion2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::CharacterMotion2DClient::GroundState> : EnumTable<haylen::physics2d::CharacterMotion2DClient::GroundState> {
    static constexpr std::array<Entry, 3> kNames{{{"onGround", Value::OnGround}, {"onSteepGround", Value::OnSteepGround}, {"inAir", Value::InAir}}};
};

template <> struct EnumNames<haylen::physics2d::CharacterMotion2DClient::Fit> : EnumTable<haylen::physics2d::CharacterMotion2DClient::Fit> {
    static constexpr std::array<Entry, 2> kNames{{{"checked", Value::Checked}, {"forced", Value::Forced}}};
};

} // namespace haylen::core
