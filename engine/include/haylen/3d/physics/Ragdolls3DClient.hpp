// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `b663e4f3fcf122df584587b48b4e516495e2a07cc5aaef32e7ccb7c0c8e95069`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The client of the service `haylen.physics3d.Ragdolls3D`, which calls the table of its provider. The ragdolls of the 3D worlds, a dynamic body for each bone of a skeleton that has a part, which plugins add, pose and drive, whoever made them: a plugin, a script or C++. A ragdoll is known by its world and the body of its root part, the one part without an ancestor. Its bodies and its joints are those of `Bodies3D` and `Joints3D`. One that was removed fails with `stale`.
class Ragdolls3DClient final {
  public:
    // A part of a new ragdoll on a bone.
    struct Part {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_RAGDOLLS3D_PART_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Ragdolls3D.Part";

        std::string_view bone{};
        HaylenHandle shape{};
        haylen::math::Vec3 position{};
        haylen::math::Quat rotation{};
        bool hasMass{};
        float mass{};
        haylen::math::Vec3 axis{};
        float swingLimit{};
        float twistLower{};
        float twistUpper{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DRagdolls3DPart toC(const Part& value) noexcept {
            HaylenPhysics3DRagdolls3DPart result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.bone = haylen::core::ContractValues::toC(value.bone);
            result.shape = value.shape;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.hasMass = value.hasMass;
            result.mass = value.mass;
            result.axis = haylen::core::ContractValues::toC(value.axis);
            result.swingLimit = value.swingLimit;
            result.twistLower = value.twistLower;
            result.twistUpper = value.twistUpper;
            return result;
        }
        [[nodiscard]] static Part fromC(const HaylenPhysics3DRagdolls3DPart& value) noexcept {
            Part result;
            result.bone = haylen::core::ContractValues::fromC(value.bone);
            result.shape = value.shape;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.hasMass = value.hasMass;
            result.mass = value.mass;
            result.axis = haylen::core::ContractValues::fromC(value.axis);
            result.swingLimit = value.swingLimit;
            result.twistLower = value.twistLower;
            result.twistUpper = value.twistUpper;
            result.next = value.header.next;
            return result;
        }
    };

    // A new ragdoll, whose every option counts as it is.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_RAGDOLLS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Ragdolls3D.Options";

        HaylenHandle skeleton{};
        std::span<const HaylenPhysics3DRagdolls3DPart> parts{};
        BodyTransform3D placement{};
        float motorFrequency{};
        float motorDamping{};
        float maxMotorTorque{};
        float linearDamping{};
        float angularDamping{};
        Simulation3DClient::Filter filter{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DRagdolls3DOptions toC(const Options& value) noexcept {
            HaylenPhysics3DRagdolls3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.skeleton = value.skeleton;
            result.parts = value.parts.data();
            result.partsCount = value.parts.size();
            result.placement = BodyTransform3D::toC(value.placement);
            result.motorFrequency = value.motorFrequency;
            result.motorDamping = value.motorDamping;
            result.maxMotorTorque = value.maxMotorTorque;
            result.linearDamping = value.linearDamping;
            result.angularDamping = value.angularDamping;
            result.filter = Simulation3DClient::Filter::toC(value.filter);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPhysics3DRagdolls3DOptions& value) noexcept {
            Options result;
            result.skeleton = value.skeleton;
            result.parts = value.partsCount == 0 ? std::span<const HaylenPhysics3DRagdolls3DPart>() : std::span<const HaylenPhysics3DRagdolls3DPart>(value.parts, value.partsCount);
            result.placement = BodyTransform3D::fromC(value.placement);
            result.motorFrequency = value.motorFrequency;
            result.motorDamping = value.motorDamping;
            result.maxMotorTorque = value.maxMotorTorque;
            result.linearDamping = value.linearDamping;
            result.angularDamping = value.angularDamping;
            result.filter = Simulation3DClient::Filter::fromC(value.filter);
            result.next = value.header.next;
            return result;
        }
    };

    // A part of a ragdoll.
    struct PartState {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_RAGDOLLS3D_PART_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Ragdolls3D.PartState";

        std::string_view bone{};
        HaylenHandle body{};
        HaylenHandle joint{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DRagdolls3DPartState toC(const PartState& value) noexcept {
            HaylenPhysics3DRagdolls3DPartState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.bone = haylen::core::ContractValues::toC(value.bone);
            result.body = value.body;
            result.joint = value.joint;
            return result;
        }
        [[nodiscard]] static PartState fromC(const HaylenPhysics3DRagdolls3DPartState& value) noexcept {
            PartState result;
            result.bone = haylen::core::ContractValues::fromC(value.bone);
            result.body = value.body;
            result.joint = value.joint;
            result.next = value.header.next;
            return result;
        }
    };

    // A ragdoll of a world.
    struct RagdollEntry {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_RAGDOLLS3D_RAGDOLL_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Ragdolls3D.RagdollEntry";

        HaylenHandle ragdoll{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DRagdolls3DRagdollEntry toC(const RagdollEntry& value) noexcept {
            HaylenPhysics3DRagdolls3DRagdollEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.ragdoll = value.ragdoll;
            return result;
        }
        [[nodiscard]] static RagdollEntry fromC(const HaylenPhysics3DRagdolls3DRagdollEntry& value) noexcept {
            RagdollEntry result;
            result.ragdoll = value.ragdoll;
            result.next = value.header.next;
            return result;
        }
    };

    // A ragdoll with its world.
    struct RagdollOfWorld {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_RAGDOLLS3D_RAGDOLL_OF_WORLD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Ragdolls3D.RagdollOfWorld";

        HaylenHandle world{};
        HaylenHandle ragdoll{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DRagdolls3DRagdollOfWorld toC(const RagdollOfWorld& value) noexcept {
            HaylenPhysics3DRagdolls3DRagdollOfWorld result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.world = value.world;
            result.ragdoll = value.ragdoll;
            return result;
        }
        [[nodiscard]] static RagdollOfWorld fromC(const HaylenPhysics3DRagdolls3DRagdollOfWorld& value) noexcept {
            RagdollOfWorld result;
            result.world = value.world;
            result.ragdoll = value.ragdoll;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics3d.Ragdolls3D";

    Ragdolls3DClient() = default;
    explicit Ragdolls3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DRagdolls3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Ragdolls3DClient::Options getDefaultOptions() const noexcept {
        HaylenPhysics3DRagdolls3DOptions result{};
        table->getDefaultOptions(self, &result);
        return Ragdolls3DClient::Options::fromC(result);
    }

    HaylenHandle add(HaylenHandle world, HaylenOwner owner, const Ragdolls3DClient::Options& options) const {
        const HaylenPhysics3DRagdolls3DOptions optionsValue = Ragdolls3DClient::Options::toC(options);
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

    [[nodiscard]] std::uint64_t getPartCount(HaylenHandle world, HaylenHandle ragdoll) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getPartCount(self, world, ragdoll, &result, failure.getError());
        failure.check(code, kName, "getPartCount");
        return result;
    }

    [[nodiscard]] Ragdolls3DClient::PartState getPart(HaylenHandle world, HaylenHandle ragdoll, std::uint64_t index) const {
        HaylenPhysics3DRagdolls3DPartState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getPart(self, world, ragdoll, index, &result, failure.getError());
        failure.check(code, kName, "getPart");
        return Ragdolls3DClient::PartState::fromC(result);
    }

    void getBones(HaylenHandle world, HaylenHandle ragdoll, HaylenSink bones) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBones(self, world, ragdoll, bones, failure.getError());
        failure.check(code, kName, "getBones");
    }

    void setPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const BodyTransform3D& placement) const {
        const HaylenPhysics3DBodyTransform3D placementValue = BodyTransform3D::toC(placement);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPose(self, world, ragdoll, values, &placementValue, failure.getError());
        failure.check(code, kName, "setPose");
    }

    void moveToPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const BodyTransform3D& placement, float seconds) const {
        const HaylenPhysics3DBodyTransform3D placementValue = BodyTransform3D::toC(placement);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->moveToPose(self, world, ragdoll, values, &placementValue, seconds, failure.getError());
        failure.check(code, kName, "moveToPose");
    }

    void driveToPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->driveToPose(self, world, ragdoll, values, failure.getError());
        failure.check(code, kName, "driveToPose");
    }

    [[nodiscard]] BodyTransform3D readPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values) const {
        HaylenPhysics3DBodyTransform3D result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readPose(self, world, ragdoll, values, &result, failure.getError());
        failure.check(code, kName, "readPose");
        return BodyTransform3D::fromC(result);
    }

    [[nodiscard]] bool isKinematic(HaylenHandle world, HaylenHandle ragdoll) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isKinematic(self, world, ragdoll, &result, failure.getError());
        failure.check(code, kName, "isKinematic");
        return result;
    }

    void makeKinematic(HaylenHandle world, HaylenHandle ragdoll) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeKinematic(self, world, ragdoll, failure.getError());
        failure.check(code, kName, "makeKinematic");
    }

    void makeDynamic(HaylenHandle world, HaylenHandle ragdoll) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeDynamic(self, world, ragdoll, failure.getError());
        failure.check(code, kName, "makeDynamic");
    }

    [[nodiscard]] float getMotorStrength(HaylenHandle world, HaylenHandle ragdoll) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getMotorStrength(self, world, ragdoll, &result, failure.getError());
        failure.check(code, kName, "getMotorStrength");
        return result;
    }

    void setMotorStrength(HaylenHandle world, HaylenHandle ragdoll, float strength) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setMotorStrength(self, world, ragdoll, strength, failure.getError());
        failure.check(code, kName, "setMotorStrength");
    }

    void joinAnimator(HaylenHandle world, HaylenHandle ragdoll, std::uint64_t tree, std::uint64_t node, std::string_view name, float weight) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->joinAnimator(self, world, ragdoll, tree, node, haylen::core::ContractValues::toC(name), weight, failure.getError());
        failure.check(code, kName, "joinAnimator");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle ragdoll) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, world, ragdoll, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] Ragdolls3DClient::RagdollOfWorld fromInstance(HaylenInstance instance) const {
        HaylenPhysics3DRagdolls3DRagdollOfWorld result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return Ragdolls3DClient::RagdollOfWorld::fromC(result);
    }

  private:
    const HaylenPhysics3DRagdolls3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d
