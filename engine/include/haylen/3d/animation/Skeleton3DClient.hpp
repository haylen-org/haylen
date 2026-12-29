// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `36669ee3fb330c308e0097eec86e1136cfdf69bb0fee2c5676bbb209bcca4e23`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::animation3d {

// The client of the interface `haylen.animation3d.Skeleton3D`, which calls the table of its provider. The skeleton of a character: its bones by their indices, each after its parent. It is valid during the call that received it, on the frame thread.
class Skeleton3DClient final {
  public:
    // A place, a turn and a scale, such as those of a bone in the space of its parent.
    struct Transform {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_SKELETON3D_TRANSFORM_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Skeleton3D.Transform";

        haylen::math::Vec3 position{};
        haylen::math::Quat rotation{};
        haylen::math::Vec3 scale{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DSkeleton3DTransform toC(const Transform& value) noexcept {
            HaylenAnimation3DSkeleton3DTransform result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.scale = haylen::core::ContractValues::toC(value.scale);
            return result;
        }
        [[nodiscard]] static Transform fromC(const HaylenAnimation3DSkeleton3DTransform& value) noexcept {
            Transform result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.scale = haylen::core::ContractValues::fromC(value.scale);
            result.next = value.header.next;
            return result;
        }
    };

    // A bone of a skeleton.
    struct Bone {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION3D_SKELETON3D_BONE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation3d.Skeleton3D.Bone";

        std::string_view name{};
        bool hasParent{};
        std::uint64_t parent{};
        Skeleton3DClient::Transform rest{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimation3DSkeleton3DBone toC(const Bone& value) noexcept {
            HaylenAnimation3DSkeleton3DBone result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.hasParent = value.hasParent;
            result.parent = value.parent;
            result.rest = Skeleton3DClient::Transform::toC(value.rest);
            return result;
        }
        [[nodiscard]] static Bone fromC(const HaylenAnimation3DSkeleton3DBone& value) noexcept {
            Bone result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.hasParent = value.hasParent;
            result.parent = value.parent;
            result.rest = Skeleton3DClient::Transform::fromC(value.rest);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation3d.Skeleton3D";

    Skeleton3DClient() = default;
    explicit Skeleton3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation3DSkeleton3DTable*>(object.table)), self(object.self) {}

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

    [[nodiscard]] Skeleton3DClient::Bone getBone(std::uint64_t bone) const {
        HaylenAnimation3DSkeleton3DBone result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBone(self, bone, &result, failure.getError());
        failure.check(code, kName, "getBone");
        return Skeleton3DClient::Bone::fromC(result);
    }

    [[nodiscard]] std::uint64_t findBone(std::string_view name) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findBone(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "findBone");
        return result;
    }

  private:
    const HaylenAnimation3DSkeleton3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation3d
