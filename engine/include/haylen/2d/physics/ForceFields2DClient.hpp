// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `f41f8757288e8c1bb9bf3c56c3681cf5aba7c63b4b17db5abd15212a98b1ca30`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The client of the service `haylen.physics2d.ForceFields2D`, which calls the table of its provider. The force fields that plugins add to the 2D worlds: areas that push the bodies inside them in every step, such as a magnet, wind or water, without a call for each body, with the regions that they leave out. A field that was removed, or whose owner or world ended, fails with `stale`.
class ForceFields2DClient final {
  public:
    // What a field does to the bodies inside it.
    enum class Kind : std::uint32_t {
        Radial,
        Directional,
        Vortex,
        Buoyancy,
        Wind,
    };

    // How the strength of a field fades with the distance from its center.
    enum class Falloff : std::uint32_t {
        None,
        Linear,
        InverseSquare,
    };

    // A rectangle that the field never reaches, such as the hold of a boat or a shelter from the wind, so it leaves alone the bodies whose center of mass lies inside.
    struct Exclusion {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_FORCE_FIELDS2D_EXCLUSION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.ForceFields2D.Exclusion";

        HaylenHandle body{};
        haylen::math::Vec2 position{};
        float rotation{};
        haylen::math::Vec2 size{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DForceFields2DExclusion toC(const Exclusion& value) noexcept {
            HaylenPhysics2DForceFields2DExclusion result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.body = value.body;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = value.rotation;
            result.size = haylen::core::ContractValues::toC(value.size);
            return result;
        }
        [[nodiscard]] static Exclusion fromC(const HaylenPhysics2DForceFields2DExclusion& value) noexcept {
            Exclusion result;
            result.body = value.body;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = value.rotation;
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.next = value.header.next;
            return result;
        }
    };

    // A field over a circle, a rectangle or a polygon, whose every option counts as it is.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_FORCE_FIELDS2D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.ForceFields2D.Options";

        ForceFields2DClient::Kind kind{};
        haylen::math::Vec2 position{};
        float radius{};
        haylen::math::Vec2 size{};
        std::span<const HaylenVec2> points{};
        float strength{};
        haylen::math::Vec2 direction{};
        ForceFields2DClient::Falloff falloff{};
        float minDistance{};
        bool acceleration{};
        float density{};
        float linearDrag{};
        float angularDrag{};
        float airDrag{};
        float lift{};
        haylen::math::Vec2 flow{};
        std::span<const HaylenPhysics2DForceFields2DExclusion> exclusions{};
        Simulation2DClient::Filter filter{};
        bool enabled{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DForceFields2DOptions toC(const Options& value) noexcept {
            HaylenPhysics2DForceFields2DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.radius = value.radius;
            result.size = haylen::core::ContractValues::toC(value.size);
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            result.strength = value.strength;
            result.direction = haylen::core::ContractValues::toC(value.direction);
            result.falloff = static_cast<std::uint32_t>(value.falloff);
            result.minDistance = value.minDistance;
            result.acceleration = value.acceleration;
            result.density = value.density;
            result.linearDrag = value.linearDrag;
            result.angularDrag = value.angularDrag;
            result.airDrag = value.airDrag;
            result.lift = value.lift;
            result.flow = haylen::core::ContractValues::toC(value.flow);
            result.exclusions = value.exclusions.data();
            result.exclusionsCount = value.exclusions.size();
            result.filter = Simulation2DClient::Filter::toC(value.filter);
            result.enabled = value.enabled;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPhysics2DForceFields2DOptions& value) noexcept {
            Options result;
            result.kind = static_cast<ForceFields2DClient::Kind>(value.kind);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.radius = value.radius;
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.points = value.pointsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.points, value.pointsCount);
            result.strength = value.strength;
            result.direction = haylen::core::ContractValues::fromC(value.direction);
            result.falloff = static_cast<ForceFields2DClient::Falloff>(value.falloff);
            result.minDistance = value.minDistance;
            result.acceleration = value.acceleration;
            result.density = value.density;
            result.linearDrag = value.linearDrag;
            result.angularDrag = value.angularDrag;
            result.airDrag = value.airDrag;
            result.lift = value.lift;
            result.flow = haylen::core::ContractValues::fromC(value.flow);
            result.exclusions = value.exclusionsCount == 0 ? std::span<const HaylenPhysics2DForceFields2DExclusion>() : std::span<const HaylenPhysics2DForceFields2DExclusion>(value.exclusions, value.exclusionsCount);
            result.filter = Simulation2DClient::Filter::fromC(value.filter);
            result.enabled = value.enabled;
            result.next = value.header.next;
            return result;
        }
    };

    // What a field does now.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_FORCE_FIELDS2D_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.ForceFields2D.State";

        haylen::math::Rect2D bounds{};
        std::uint32_t bodyCount{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DForceFields2DState toC(const State& value) noexcept {
            HaylenPhysics2DForceFields2DState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            result.bodyCount = value.bodyCount;
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenPhysics2DForceFields2DState& value) noexcept {
            State result;
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.bodyCount = value.bodyCount;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics2d.ForceFields2D";

    ForceFields2DClient() = default;
    explicit ForceFields2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DForceFields2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] ForceFields2DClient::Options getDefaultOptions() const noexcept {
        HaylenPhysics2DForceFields2DOptions result{};
        table->getDefaultOptions(self, &result);
        return ForceFields2DClient::Options::fromC(result);
    }

    HaylenHandle add(HaylenHandle world, HaylenOwner owner, const ForceFields2DClient::Options& options) const {
        const HaylenPhysics2DForceFields2DOptions optionsValue = ForceFields2DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, world, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void configure(HaylenHandle field, const ForceFields2DClient::Options& options) const {
        const HaylenPhysics2DForceFields2DOptions optionsValue = ForceFields2DClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->configure(self, field, &optionsValue, failure.getError());
        failure.check(code, kName, "configure");
    }

    [[nodiscard]] ForceFields2DClient::State getState(HaylenHandle field) const {
        HaylenPhysics2DForceFields2DState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getState(self, field, &result, failure.getError());
        failure.check(code, kName, "getState");
        return ForceFields2DClient::State::fromC(result);
    }

    void remove(HaylenHandle field) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, field, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenPhysics2DForceFields2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::ForceFields2DClient::Kind> : EnumTable<haylen::physics2d::ForceFields2DClient::Kind> {
    static constexpr std::array<Entry, 5> kNames{{{"radial", Value::Radial}, {"directional", Value::Directional}, {"vortex", Value::Vortex}, {"buoyancy", Value::Buoyancy}, {"wind", Value::Wind}}};
};

template <> struct EnumNames<haylen::physics2d::ForceFields2DClient::Falloff> : EnumTable<haylen::physics2d::ForceFields2DClient::Falloff> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"linear", Value::Linear}, {"inverseSquare", Value::InverseSquare}}};
};

} // namespace haylen::core
