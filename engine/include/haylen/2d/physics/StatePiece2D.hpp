// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `c0f26b1dccd44e4e45e7b5ede8aeed3d12786d97d47559a81e64dfc4e85bf582`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractValues.hpp"

namespace haylen::physics2d {

// A piece of a saved state.
struct StatePiece2D {
    std::span<const std::byte> data{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPhysics2DStatePiece2D toC(const StatePiece2D& value) noexcept {
        HaylenPhysics2DStatePiece2D result{};
        result.header.type = HAYLEN_PHYSICS2D_STATE_PIECE2D_TYPE;
        result.header.next = value.next;
        result.data = haylen::core::ContractValues::toC(value.data);
        return result;
    }
    [[nodiscard]] static StatePiece2D fromC(const HaylenPhysics2DStatePiece2D& value) noexcept {
        StatePiece2D result;
        result.data = haylen::core::ContractValues::fromC(value.data);
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::physics2d
