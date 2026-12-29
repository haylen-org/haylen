// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `2615fc9fb470baeef14363d3c2a65daf90525fee274a25bd9f60a5584e667357`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/animation/Skeleton3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::animation3d {

// The client of the interface `haylen.animation3d.ModifierPose3D`, which calls the table of its provider. The pose of a character that a skeleton modifier moves in one update, as the clips and the modifiers before it left it. A bone is an index of the skeleton that the modifier was bound to, and the space of the skeleton is the space of the node of the animator. The pose is valid during the call that received it, on the frame thread.
class ModifierPose3DClient final {
  public:
    // A ray in the world.
    struct Ray {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_MODIFIER_POSE3D_RAY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.ModifierPose3D.Ray";

        haylen::math::Vec3 origin{};
        haylen::math::Vec3 direction{};
        float length{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DModifierPose3DRay toC(const Ray& value) noexcept {
            HaylenAnimation3DModifierPose3DRay result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.origin = haylen::core::ContractValues::toC(value.origin);
            result.direction = haylen::core::ContractValues::toC(value.direction);
            result.length = value.length;
            return result;
        }
        [[nodiscard]] static Ray fromC(const HaylenAnimation3DModifierPose3DRay& value) noexcept {
            Ray result;
            result.origin = haylen::core::ContractValues::fromC(value.origin);
            result.direction = haylen::core::ContractValues::fromC(value.direction);
            result.length = value.length;
            result.next = value.header.next;
            return result;
        }
    };

    // Where a ray meets the ground.
    struct GroundHit {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_MODIFIER_POSE3D_GROUND_HIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.ModifierPose3D.GroundHit";

        bool found{};
        haylen::math::Vec3 point{};
        haylen::math::Vec3 normal{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DModifierPose3DGroundHit toC(const GroundHit& value) noexcept {
            HaylenAnimation3DModifierPose3DGroundHit result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.found = value.found;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.normal = haylen::core::ContractValues::toC(value.normal);
            return result;
        }
        [[nodiscard]] static GroundHit fromC(const HaylenAnimation3DModifierPose3DGroundHit& value) noexcept {
            GroundHit result;
            result.found = value.found;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.next = value.header.next;
            return result;
        }
    };

    // A face that a session of XR tracks.
    struct TrackedFace {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_MODIFIER_POSE3D_TRACKED_FACE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.ModifierPose3D.TrackedFace";

        haylen::xr::TrackingClient::Face face{};
        std::span<const float> weights{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DModifierPose3DTrackedFace toC(const TrackedFace& value) noexcept {
            HaylenAnimation3DModifierPose3DTrackedFace result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.face = haylen::xr::TrackingClient::Face::toC(value.face);
            result.weights = value.weights.data();
            result.weightsCount = value.weights.size();
            return result;
        }
        [[nodiscard]] static TrackedFace fromC(const HaylenAnimation3DModifierPose3DTrackedFace& value) noexcept {
            TrackedFace result;
            result.face = haylen::xr::TrackingClient::Face::fromC(value.face);
            result.weights = value.weightsCount == 0 ? std::span<const float>() : std::span<const float>(value.weights, value.weightsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation3d.ModifierPose3D";

    ModifierPose3DClient() = default;
    explicit ModifierPose3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation3DModifierPose3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getDeltaSeconds == nullptr) {
            return "the function \"getDeltaSeconds\"";
        }
        if (table->getWorld == nullptr) {
            return "the function \"getWorld\"";
        }
        if (table->getTransform == nullptr) {
            return "the function \"getTransform\"";
        }
        if (table->setTransform == nullptr) {
            return "the function \"setTransform\"";
        }
        if (table->getModelTransform == nullptr) {
            return "the function \"getModelTransform\"";
        }
        if (table->setModelTransform == nullptr) {
            return "the function \"setModelTransform\"";
        }
        if (table->rotateModel == nullptr) {
            return "the function \"rotateModel\"";
        }
        if (table->getBoneAxis == nullptr) {
            return "the function \"getBoneAxis\"";
        }
        if (table->getTarget == nullptr) {
            return "the function \"getTarget\"";
        }
        if (table->toSkeleton == nullptr) {
            return "the function \"toSkeleton\"";
        }
        if (table->castGround == nullptr) {
            return "the function \"castGround\"";
        }
        if (table->readHand == nullptr) {
            return "the function \"readHand\"";
        }
        if (table->readBody == nullptr) {
            return "the function \"readBody\"";
        }
        if (table->readFace == nullptr) {
            return "the function \"readFace\"";
        }
        return {};
    }

    [[nodiscard]] float getDeltaSeconds() const noexcept {
        return table->getDeltaSeconds(self);
    }

    [[nodiscard]] Skeleton3DClient::Transform getWorld() const noexcept {
        HaylenAnimation3DSkeleton3DTransform result{};
        table->getWorld(self, &result);
        return Skeleton3DClient::Transform::fromC(result);
    }

    [[nodiscard]] Skeleton3DClient::Transform getTransform(std::uint64_t bone) const {
        HaylenAnimation3DSkeleton3DTransform result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTransform(self, bone, &result, failure.getError());
        failure.check(code, kName, "getTransform");
        return Skeleton3DClient::Transform::fromC(result);
    }

    void setTransform(std::uint64_t bone, const Skeleton3DClient::Transform& transform) const {
        const HaylenAnimation3DSkeleton3DTransform transformValue = Skeleton3DClient::Transform::toC(transform);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTransform(self, bone, &transformValue, failure.getError());
        failure.check(code, kName, "setTransform");
    }

    [[nodiscard]] Skeleton3DClient::Transform getModelTransform(std::uint64_t bone) const {
        HaylenAnimation3DSkeleton3DTransform result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getModelTransform(self, bone, &result, failure.getError());
        failure.check(code, kName, "getModelTransform");
        return Skeleton3DClient::Transform::fromC(result);
    }

    void setModelTransform(std::uint64_t bone, const Skeleton3DClient::Transform& transform) const {
        const HaylenAnimation3DSkeleton3DTransform transformValue = Skeleton3DClient::Transform::toC(transform);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setModelTransform(self, bone, &transformValue, failure.getError());
        failure.check(code, kName, "setModelTransform");
    }

    void rotateModel(std::uint64_t bone, haylen::math::Quat rotation) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->rotateModel(self, bone, haylen::core::ContractValues::toC(rotation), failure.getError());
        failure.check(code, kName, "rotateModel");
    }

    [[nodiscard]] haylen::math::Vec3 getBoneAxis(std::uint64_t bone) const {
        HaylenVec3 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBoneAxis(self, bone, &result, failure.getError());
        failure.check(code, kName, "getBoneAxis");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] Skeleton3DClient::Transform getTarget() const noexcept {
        HaylenAnimation3DSkeleton3DTransform result{};
        table->getTarget(self, &result);
        return Skeleton3DClient::Transform::fromC(result);
    }

    [[nodiscard]] Skeleton3DClient::Transform toSkeleton(const Skeleton3DClient::Transform& transform) const {
        const HaylenAnimation3DSkeleton3DTransform transformValue = Skeleton3DClient::Transform::toC(transform);
        HaylenAnimation3DSkeleton3DTransform result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->toSkeleton(self, &transformValue, &result, failure.getError());
        failure.check(code, kName, "toSkeleton");
        return Skeleton3DClient::Transform::fromC(result);
    }

    [[nodiscard]] ModifierPose3DClient::GroundHit castGround(const ModifierPose3DClient::Ray& ray, std::span<const HaylenString> categories) const {
        const HaylenAnimation3DModifierPose3DRay rayValue = ModifierPose3DClient::Ray::toC(ray);
        HaylenAnimation3DModifierPose3DGroundHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castGround(self, &rayValue, categories.data(), categories.size(), &result, failure.getError());
        failure.check(code, kName, "castGround");
        return ModifierPose3DClient::GroundHit::fromC(result);
    }

    [[nodiscard]] haylen::xr::TrackingClient::Hand readHand(haylen::xr::SessionClient::Handedness handedness, HaylenSink joints) const {
        HaylenXrTrackingHand result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readHand(self, static_cast<std::uint32_t>(handedness), joints, &result, failure.getError());
        failure.check(code, kName, "readHand");
        return haylen::xr::TrackingClient::Hand::fromC(result);
    }

    void readBody(HaylenSink joints) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readBody(self, joints, failure.getError());
        failure.check(code, kName, "readBody");
    }

    [[nodiscard]] ModifierPose3DClient::TrackedFace readFace() const {
        HaylenAnimation3DModifierPose3DTrackedFace result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readFace(self, &result, failure.getError());
        failure.check(code, kName, "readFace");
        return ModifierPose3DClient::TrackedFace::fromC(result);
    }

  private:
    const HaylenAnimation3DModifierPose3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation3d
