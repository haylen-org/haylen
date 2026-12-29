// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `3d3f0ccc9bf4059661abb43a7990b7ca86fd4235f05299fbf6448be9ce894ee1`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::animation2d {

// The client of the interface `haylen.animation2d.Skeleton2D`, which calls the table of its provider. The skeleton of a character: its bones by their indices, each after its parent. It is valid during the call that received it, on the frame thread.
class Skeleton2DClient final {
  public:
    // A place, a turn and a scale, such as those of a bone in the space of its parent, where y grows downward.
    struct Transform {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION2D_SKELETON2D_TRANSFORM_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation2d.Skeleton2D.Transform";

        haylen::math::Vec2 position{};
        float rotation{};
        haylen::math::Vec2 scale{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation2DSkeleton2DTransform toC(const Transform& value) noexcept {
            HaylenAnimation2DSkeleton2DTransform result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = value.rotation;
            result.scale = haylen::core::ContractValues::toC(value.scale);
            return result;
        }
        [[nodiscard]] static Transform fromC(const HaylenAnimation2DSkeleton2DTransform& value) noexcept {
            Transform result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = value.rotation;
            result.scale = haylen::core::ContractValues::fromC(value.scale);
            result.next = value.header.next;
            return result;
        }
    };

    // A bone of a skeleton.
    struct Bone {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION2D_SKELETON2D_BONE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation2d.Skeleton2D.Bone";

        std::string_view name{};
        bool hasParent{};
        std::uint64_t parent{};
        Skeleton2DClient::Transform rest{};
        float length{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation2DSkeleton2DBone toC(const Bone& value) noexcept {
            HaylenAnimation2DSkeleton2DBone result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.hasParent = value.hasParent;
            result.parent = value.parent;
            result.rest = Skeleton2DClient::Transform::toC(value.rest);
            result.length = value.length;
            return result;
        }
        [[nodiscard]] static Bone fromC(const HaylenAnimation2DSkeleton2DBone& value) noexcept {
            Bone result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.hasParent = value.hasParent;
            result.parent = value.parent;
            result.rest = Skeleton2DClient::Transform::fromC(value.rest);
            result.length = value.length;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation2d.Skeleton2D";

    Skeleton2DClient() = default;
    explicit Skeleton2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation2DSkeleton2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getBoneCount == nullptr) {
            return "the function \"getBoneCount\"";
        }
        if (table->getBone == nullptr) {
            return "the function \"getBone\"";
        }
        if (table->findBone == nullptr) {
            return "the function \"findBone\"";
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getBoneCount() const noexcept {
        return table->getBoneCount(self);
    }

    [[nodiscard]] Skeleton2DClient::Bone getBone(std::uint64_t bone) const {
        HaylenAnimation2DSkeleton2DBone result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBone(self, bone, &result, failure.getError());
        failure.check(code, kName, "getBone");
        return Skeleton2DClient::Bone::fromC(result);
    }

    [[nodiscard]] std::uint64_t findBone(std::string_view name) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findBone(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "findBone");
        return result;
    }

  private:
    const HaylenAnimation2DSkeleton2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation2d
