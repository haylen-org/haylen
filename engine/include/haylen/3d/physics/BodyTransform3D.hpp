// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `a5b429c07a0afc8492b9bebea6007732ad5a97493fd0cc4af075de089359ba33`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The position and the rotation of a body, a character, a wheel or a shape that a query places.
struct BodyTransform3D {
    static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE;
    static constexpr std::string_view kTypeName = "haylen.physics3d.BodyTransform3D";

    haylen::math::Vec3 position{};
    haylen::math::Quat rotation{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPhysics3DBodyTransform3D toC(const BodyTransform3D& value) noexcept {
        HaylenPhysics3DBodyTransform3D result{};
        result.header.type = kType;
        result.header.next = value.next;
        result.position = haylen::core::ContractValues::toC(value.position);
        result.rotation = haylen::core::ContractValues::toC(value.rotation);
        return result;
    }
    [[nodiscard]] static BodyTransform3D fromC(const HaylenPhysics3DBodyTransform3D& value) noexcept {
        BodyTransform3D result;
        result.position = haylen::core::ContractValues::fromC(value.position);
        result.rotation = haylen::core::ContractValues::fromC(value.rotation);
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::physics3d
