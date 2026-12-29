// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `5c1dc154cd03a196b17775ee54bef951566733af010e838d4eedb1b9b0446685`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/animation/Skeleton2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation2D.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::animation2d {

// The client of the interface `haylen.animation2d.ModifierPose2D`, which calls the table of its provider. The pose of a character that a skeleton modifier moves in one update, as the clips, the constraints of the skeleton and the modifiers before it left it. A bone is an index of the skeleton that the modifier was bound to, and the space of the skeleton is the space of the node of the animator. The pose is valid during the call that received it, on the frame thread.
class ModifierPose2DClient final {
  public:
    static constexpr std::string_view kName = "haylen.animation2d.ModifierPose2D";

    ModifierPose2DClient() = default;
    explicit ModifierPose2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation2DModifierPose2DTable*>(object.table)), self(object.self) {}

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
        if (table->getTarget == nullptr) {
            return "the function \"getTarget\"";
        }
        if (table->toSkeleton == nullptr) {
            return "the function \"toSkeleton\"";
        }
        return {};
    }

    [[nodiscard]] float getDeltaSeconds() const noexcept {
        return table->getDeltaSeconds(self);
    }

    [[nodiscard]] Skeleton2DClient::Transform getWorld() const noexcept {
        HaylenAnimation2DSkeleton2DTransform result{};
        table->getWorld(self, &result);
        return Skeleton2DClient::Transform::fromC(result);
    }

    [[nodiscard]] Skeleton2DClient::Transform getTransform(std::uint64_t bone) const {
        HaylenAnimation2DSkeleton2DTransform result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTransform(self, bone, &result, failure.getError());
        failure.check(code, kName, "getTransform");
        return Skeleton2DClient::Transform::fromC(result);
    }

    void setTransform(std::uint64_t bone, const Skeleton2DClient::Transform& transform) const {
        const HaylenAnimation2DSkeleton2DTransform transformValue = Skeleton2DClient::Transform::toC(transform);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTransform(self, bone, &transformValue, failure.getError());
        failure.check(code, kName, "setTransform");
    }

    [[nodiscard]] Skeleton2DClient::Transform getModelTransform(std::uint64_t bone) const {
        HaylenAnimation2DSkeleton2DTransform result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getModelTransform(self, bone, &result, failure.getError());
        failure.check(code, kName, "getModelTransform");
        return Skeleton2DClient::Transform::fromC(result);
    }

    void setModelTransform(std::uint64_t bone, const Skeleton2DClient::Transform& transform) const {
        const HaylenAnimation2DSkeleton2DTransform transformValue = Skeleton2DClient::Transform::toC(transform);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setModelTransform(self, bone, &transformValue, failure.getError());
        failure.check(code, kName, "setModelTransform");
    }

    void rotateModel(std::uint64_t bone, float radians) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->rotateModel(self, bone, radians, failure.getError());
        failure.check(code, kName, "rotateModel");
    }

    [[nodiscard]] Skeleton2DClient::Transform getTarget() const noexcept {
        HaylenAnimation2DSkeleton2DTransform result{};
        table->getTarget(self, &result);
        return Skeleton2DClient::Transform::fromC(result);
    }

    [[nodiscard]] Skeleton2DClient::Transform toSkeleton(const Skeleton2DClient::Transform& transform) const {
        const HaylenAnimation2DSkeleton2DTransform transformValue = Skeleton2DClient::Transform::toC(transform);
        HaylenAnimation2DSkeleton2DTransform result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->toSkeleton(self, &transformValue, &result, failure.getError());
        failure.check(code, kName, "toSkeleton");
        return Skeleton2DClient::Transform::fromC(result);
    }

  private:
    const HaylenAnimation2DModifierPose2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation2d
