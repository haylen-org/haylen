// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `c34a05e7e9c739cf8e88b504f2046ca2b21fed43b117580773b24197ce04b605`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractValues.hpp"

namespace haylen::physics3d {

// A piece of a saved state.
struct StatePiece3D {
    std::span<const std::byte> data{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPhysics3DStatePiece3D toC(const StatePiece3D& value) noexcept {
        HaylenPhysics3DStatePiece3D result{};
        result.header.type = HAYLEN_PHYSICS3D_STATE_PIECE3D_TYPE;
        result.header.next = value.next;
        result.data = haylen::core::ContractValues::toC(value.data);
        return result;
    }
    [[nodiscard]] static StatePiece3D fromC(const HaylenPhysics3DStatePiece3D& value) noexcept {
        StatePiece3D result;
        result.data = haylen::core::ContractValues::fromC(value.data);
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::physics3d
