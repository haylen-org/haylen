// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `8156cbde89a22eb570645175e00150085be996050a97046db7caeacf3e8e63fe`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The client of the service `haylen.physics3d.ForceFields3D`, which calls the table of its provider. The force fields that plugins add to the 3D worlds: areas that push the bodies inside them in every step, such as a magnet, wind or water, without a call for each body, with the regions that they leave out. A field that was removed, or whose owner or world ended, fails with `stale`.
class ForceFields3DClient final {
  public:
    // What a field does to the bodies inside it.
    enum class Kind : std::uint32_t {
        Radial,
        Directional,
        Vortex,
        Wind,
        Buoyancy,
    };

    // How the strength of a field fades with the distance from its center.
    enum class Falloff : std::uint32_t {
        None,
        Linear,
        InverseSquare,
    };

    // A box that water never reaches, such as the hold of a boat below the water line, so the bodies whose center of mass lies inside float on nothing.
    struct Exclusion {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_FORCE_FIELDS3D_EXCLUSION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.ForceFields3D.Exclusion";

        HaylenHandle body{};
        haylen::math::Vec3 position{};
        haylen::math::Quat rotation{};
        haylen::math::Vec3 size{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DForceFields3DExclusion toC(const Exclusion& value) noexcept {
            HaylenPhysics3DForceFields3DExclusion result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.body = value.body;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.size = haylen::core::ContractValues::toC(value.size);
            return result;
        }
        [[nodiscard]] static Exclusion fromC(const HaylenPhysics3DForceFields3DExclusion& value) noexcept {
            Exclusion result;
            result.body = value.body;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.next = value.header.next;
            return result;
        }
    };

    // A wave of the surface of water.
    struct Wave {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_FORCE_FIELDS3D_WAVE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.ForceFields3D.Wave";

        haylen::math::Vec2 direction{};
        float wavelength{};
        float amplitude{};
        float steepness{};
        float phase{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DForceFields3DWave toC(const Wave& value) noexcept {
            HaylenPhysics3DForceFields3DWave result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.direction = haylen::core::ContractValues::toC(value.direction);
            result.wavelength = value.wavelength;
            result.amplitude = value.amplitude;
            result.steepness = value.steepness;
            result.phase = value.phase;
            return result;
        }
        [[nodiscard]] static Wave fromC(const HaylenPhysics3DForceFields3DWave& value) noexcept {
            Wave result;
            result.direction = haylen::core::ContractValues::fromC(value.direction);
            result.wavelength = value.wavelength;
            result.amplitude = value.amplitude;
            result.steepness = value.steepness;
            result.phase = value.phase;
            result.next = value.header.next;
            return result;
        }
    };

    // A field over a sphere or a box, whose every option counts as it is.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_FORCE_FIELDS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.ForceFields3D.Options";

        ForceFields3DClient::Kind kind{};
        haylen::math::Vec3 position{};
        haylen::math::Quat rotation{};
        float radius{};
        haylen::math::Vec3 size{};
        float strength{};
        haylen::math::Vec3 direction{};
        ForceFields3DClient::Falloff falloff{};
        float minDistance{};
        bool acceleration{};
        bool replaceGravity{};
        float linearDrag{};
        float angularDrag{};
        float airDrag{};
        float density{};
        haylen::math::Vec3 flow{};
        std::span<const HaylenPhysics3DForceFields3DWave> waves{};
        std::span<const HaylenVec2> flowMap{};
        std::uint32_t flowMapColumns{};
        std::span<const HaylenPhysics3DForceFields3DExclusion> exclusions{};
        std::uint32_t mask{};
        bool enabled{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DForceFields3DOptions toC(const Options& value) noexcept {
            HaylenPhysics3DForceFields3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.radius = value.radius;
            result.size = haylen::core::ContractValues::toC(value.size);
            result.strength = value.strength;
            result.direction = haylen::core::ContractValues::toC(value.direction);
            result.falloff = static_cast<std::uint32_t>(value.falloff);
            result.minDistance = value.minDistance;
            result.acceleration = value.acceleration;
            result.replaceGravity = value.replaceGravity;
            result.linearDrag = value.linearDrag;
            result.angularDrag = value.angularDrag;
            result.airDrag = value.airDrag;
            result.density = value.density;
            result.flow = haylen::core::ContractValues::toC(value.flow);
            result.waves = value.waves.data();
            result.wavesCount = value.waves.size();
            result.flowMap = value.flowMap.data();
            result.flowMapCount = value.flowMap.size();
            result.flowMapColumns = value.flowMapColumns;
            result.exclusions = value.exclusions.data();
            result.exclusionsCount = value.exclusions.size();
            result.mask = value.mask;
            result.enabled = value.enabled;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPhysics3DForceFields3DOptions& value) noexcept {
            Options result;
            result.kind = static_cast<ForceFields3DClient::Kind>(value.kind);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.radius = value.radius;
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.strength = value.strength;
            result.direction = haylen::core::ContractValues::fromC(value.direction);
            result.falloff = static_cast<ForceFields3DClient::Falloff>(value.falloff);
            result.minDistance = value.minDistance;
            result.acceleration = value.acceleration;
            result.replaceGravity = value.replaceGravity;
            result.linearDrag = value.linearDrag;
            result.angularDrag = value.angularDrag;
            result.airDrag = value.airDrag;
            result.density = value.density;
            result.flow = haylen::core::ContractValues::fromC(value.flow);
            result.waves = value.wavesCount == 0 ? std::span<const HaylenPhysics3DForceFields3DWave>() : std::span<const HaylenPhysics3DForceFields3DWave>(value.waves, value.wavesCount);
            result.flowMap = value.flowMapCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.flowMap, value.flowMapCount);
            result.flowMapColumns = value.flowMapColumns;
            result.exclusions = value.exclusionsCount == 0 ? std::span<const HaylenPhysics3DForceFields3DExclusion>() : std::span<const HaylenPhysics3DForceFields3DExclusion>(value.exclusions, value.exclusionsCount);
            result.mask = value.mask;
            result.enabled = value.enabled;
            result.next = value.header.next;
            return result;
        }
    };

    // What a field does now.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_FORCE_FIELDS3D_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.ForceFields3D.State";

        haylen::math::Box3D bounds{};
        std::uint32_t bodyCount{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DForceFields3DState toC(const State& value) noexcept {
            HaylenPhysics3DForceFields3DState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            result.bodyCount = value.bodyCount;
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenPhysics3DForceFields3DState& value) noexcept {
            State result;
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.bodyCount = value.bodyCount;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics3d.ForceFields3D";

    ForceFields3DClient() = default;
    explicit ForceFields3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DForceFields3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] ForceFields3DClient::Options getDefaultOptions() const noexcept {
        HaylenPhysics3DForceFields3DOptions result{};
        table->getDefaultOptions(self, &result);
        return ForceFields3DClient::Options::fromC(result);
    }

    HaylenHandle add(HaylenHandle world, HaylenOwner owner, const ForceFields3DClient::Options& options) const {
        const HaylenPhysics3DForceFields3DOptions optionsValue = ForceFields3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, world, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void configure(HaylenHandle field, const ForceFields3DClient::Options& options) const {
        const HaylenPhysics3DForceFields3DOptions optionsValue = ForceFields3DClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->configure(self, field, &optionsValue, failure.getError());
        failure.check(code, kName, "configure");
    }

    [[nodiscard]] ForceFields3DClient::State getState(HaylenHandle field) const {
        HaylenPhysics3DForceFields3DState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getState(self, field, &result, failure.getError());
        failure.check(code, kName, "getState");
        return ForceFields3DClient::State::fromC(result);
    }

    void remove(HaylenHandle field) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, field, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenPhysics3DForceFields3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::ForceFields3DClient::Kind> : EnumTable<haylen::physics3d::ForceFields3DClient::Kind> {
    static constexpr std::array<Entry, 5> kNames{{{"radial", Value::Radial}, {"directional", Value::Directional}, {"vortex", Value::Vortex}, {"wind", Value::Wind}, {"buoyancy", Value::Buoyancy}}};
};

template <> struct EnumNames<haylen::physics3d::ForceFields3DClient::Falloff> : EnumTable<haylen::physics3d::ForceFields3DClient::Falloff> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"linear", Value::Linear}, {"inverseSquare", Value::InverseSquare}}};
};

} // namespace haylen::core
