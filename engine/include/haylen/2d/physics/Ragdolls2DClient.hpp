// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `d151fdba82142d9a9926d8a47db38c7480b476c592c3d97993bc6e5ace034248`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The client of the service `haylen.physics2d.Ragdolls2D`, which calls the table of its provider. The ragdolls of the 2D worlds, human figures seen from the side made of eleven capsules that hinges hold together, which plugins add and take apart, whoever made them: a plugin, a script or C++. A ragdoll is known by its world and the body of its root part, the chest, so it stays known while it loses an arm or a leg. Its bodies and its joints are those of `Bodies2D` and `Joints2D`. One that was removed or lost its chest fails with `stale`.
class Ragdolls2DClient final {
  public:
    // The parts of a ragdoll.
    enum class Part : std::uint32_t {
        Head,
        Chest,
        Hips,
        UpperArmLeft,
        LowerArmLeft,
        UpperArmRight,
        LowerArmRight,
        UpperLegLeft,
        LowerLegLeft,
        UpperLegRight,
        LowerLegRight,
    };

    // A new ragdoll, whose every option counts as it is.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_RAGDOLLS2D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Ragdolls2D.Options";

        haylen::math::Vec2 position{};
        float height{};
        float density{};
        float friction{};
        float stiffness{};
        Simulation2DClient::Filter filter{};
        haylen::math::Vec2 linearVelocity{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DRagdolls2DOptions toC(const Options& value) noexcept {
            HaylenPhysics2DRagdolls2DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.height = value.height;
            result.density = value.density;
            result.friction = value.friction;
            result.stiffness = value.stiffness;
            result.filter = Simulation2DClient::Filter::toC(value.filter);
            result.linearVelocity = haylen::core::ContractValues::toC(value.linearVelocity);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPhysics2DRagdolls2DOptions& value) noexcept {
            Options result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.height = value.height;
            result.density = value.density;
            result.friction = value.friction;
            result.stiffness = value.stiffness;
            result.filter = Simulation2DClient::Filter::fromC(value.filter);
            result.linearVelocity = haylen::core::ContractValues::fromC(value.linearVelocity);
            result.next = value.header.next;
            return result;
        }
    };

    // A part of a ragdoll.
    struct PartState {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Ragdolls2D.PartState";

        HaylenHandle body{};
        HaylenHandle joint{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DRagdolls2DPartState toC(const PartState& value) noexcept {
            HaylenPhysics2DRagdolls2DPartState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.body = value.body;
            result.joint = value.joint;
            return result;
        }
        [[nodiscard]] static PartState fromC(const HaylenPhysics2DRagdolls2DPartState& value) noexcept {
            PartState result;
            result.body = value.body;
            result.joint = value.joint;
            result.next = value.header.next;
            return result;
        }
    };

    // A ragdoll of a world.
    struct RagdollEntry {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_RAGDOLLS2D_RAGDOLL_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Ragdolls2D.RagdollEntry";

        HaylenHandle ragdoll{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DRagdolls2DRagdollEntry toC(const RagdollEntry& value) noexcept {
            HaylenPhysics2DRagdolls2DRagdollEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.ragdoll = value.ragdoll;
            return result;
        }
        [[nodiscard]] static RagdollEntry fromC(const HaylenPhysics2DRagdolls2DRagdollEntry& value) noexcept {
            RagdollEntry result;
            result.ragdoll = value.ragdoll;
            result.next = value.header.next;
            return result;
        }
    };

    // A ragdoll with its world.
    struct RagdollOfWorld {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_RAGDOLLS2D_RAGDOLL_OF_WORLD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Ragdolls2D.RagdollOfWorld";

        HaylenHandle world{};
        HaylenHandle ragdoll{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DRagdolls2DRagdollOfWorld toC(const RagdollOfWorld& value) noexcept {
            HaylenPhysics2DRagdolls2DRagdollOfWorld result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.world = value.world;
            result.ragdoll = value.ragdoll;
            return result;
        }
        [[nodiscard]] static RagdollOfWorld fromC(const HaylenPhysics2DRagdolls2DRagdollOfWorld& value) noexcept {
            RagdollOfWorld result;
            result.world = value.world;
            result.ragdoll = value.ragdoll;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics2d.Ragdolls2D";

    Ragdolls2DClient() = default;
    explicit Ragdolls2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DRagdolls2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Ragdolls2DClient::Options getDefaultOptions() const noexcept {
        HaylenPhysics2DRagdolls2DOptions result{};
        table->getDefaultOptions(self, &result);
        return Ragdolls2DClient::Options::fromC(result);
    }

    HaylenHandle add(HaylenHandle world, HaylenOwner owner, const Ragdolls2DClient::Options& options) const {
        const HaylenPhysics2DRagdolls2DOptions optionsValue = Ragdolls2DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, world, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle world, HaylenHandle ragdoll) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, world, ragdoll, failure.getError());
        failure.check(code, kName, "remove");
    }

    void listRagdolls(HaylenHandle world, HaylenSink ragdolls) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listRagdolls(self, world, ragdolls, failure.getError());
        failure.check(code, kName, "listRagdolls");
    }

    [[nodiscard]] HaylenHandle findOfBody(HaylenHandle world, HaylenHandle body) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findOfBody(self, world, body, &result, failure.getError());
        failure.check(code, kName, "findOfBody");
        return result;
    }

    [[nodiscard]] Ragdolls2DClient::PartState getPart(HaylenHandle world, HaylenHandle ragdoll, Ragdolls2DClient::Part part) const {
        HaylenPhysics2DRagdolls2DPartState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getPart(self, world, ragdoll, static_cast<std::uint32_t>(part), &result, failure.getError());
        failure.check(code, kName, "getPart");
        return Ragdolls2DClient::PartState::fromC(result);
    }

    [[nodiscard]] float getMass(HaylenHandle world, HaylenHandle ragdoll) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getMass(self, world, ragdoll, &result, failure.getError());
        failure.check(code, kName, "getMass");
        return result;
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle ragdoll) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, world, ragdoll, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] Ragdolls2DClient::RagdollOfWorld fromInstance(HaylenInstance instance) const {
        HaylenPhysics2DRagdolls2DRagdollOfWorld result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return Ragdolls2DClient::RagdollOfWorld::fromC(result);
    }

  private:
    const HaylenPhysics2DRagdolls2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::Ragdolls2DClient::Part> : EnumTable<haylen::physics2d::Ragdolls2DClient::Part> {
    static constexpr std::array<Entry, 11> kNames{{{"head", Value::Head}, {"chest", Value::Chest}, {"hips", Value::Hips}, {"upperArmLeft", Value::UpperArmLeft}, {"lowerArmLeft", Value::LowerArmLeft}, {"upperArmRight", Value::UpperArmRight}, {"lowerArmRight", Value::LowerArmRight}, {"upperLegLeft", Value::UpperLegLeft}, {"lowerLegLeft", Value::LowerLegLeft}, {"upperLegRight", Value::UpperLegRight}, {"lowerLegRight", Value::LowerLegRight}}};
};

} // namespace haylen::core
