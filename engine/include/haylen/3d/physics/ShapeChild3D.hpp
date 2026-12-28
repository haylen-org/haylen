// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `1aafa04fb390a7a0cf6d1c9676ce86986500cf2e0174f8a754d80fd18567a08a`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// A child of a compound where it stands in the compound.
struct ShapeChild3D {
    static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SHAPE_CHILD3D_TYPE;
    static constexpr std::string_view kTypeName = "haylen.physics3d.ShapeChild3D";

    Shape3DClient shape{};
    haylen::math::Vec3 position{};
    haylen::math::Quat rotation{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPhysics3DShapeChild3D toC(const ShapeChild3D& value) noexcept {
        HaylenPhysics3DShapeChild3D result{};
        result.header.type = kType;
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
