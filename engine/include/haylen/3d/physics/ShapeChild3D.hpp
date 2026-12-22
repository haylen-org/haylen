// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `3ba24810b4cb4a69fb38aae652f065d08d55d790c8416a3047da8e9875d479b2`.
#pragma once

#include <cstdint>

#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// A child of a compound where it stands in the compound.
struct ShapeChild3D {
    Shape3DClient shape{};
    haylen::math::Vec3 position{};
    haylen::math::Quat rotation{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPhysics3DShapeChild3D toC(const ShapeChild3D& value) noexcept {
        HaylenPhysics3DShapeChild3D result{};
        result.header.type = HAYLEN_PHYSICS3D_SHAPE_CHILD3D_TYPE;
        result.header.next = value.next;
        result.shape = value.shape.getObject();
        result.position = haylen::core::ContractValues::toC(value.position);
        result.rotation = haylen::core::ContractValues::toC(value.rotation);
        return result;
    }
    [[nodiscard]] static ShapeChild3D fromC(const HaylenPhysics3DShapeChild3D& value) noexcept {
        ShapeChild3D result;
        result.shape = Shape3DClient(value.shape);
        result.position = haylen::core::ContractValues::fromC(value.position);
        result.rotation = haylen::core::ContractValues::fromC(value.rotation);
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::physics3d
