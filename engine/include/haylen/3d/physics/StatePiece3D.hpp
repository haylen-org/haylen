// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `8f2754d231833c6de8271463b0122559b986b88df45a895b15a4ae9c69e27cc6`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractValues.hpp"

namespace haylen::physics3d {

// A piece of a saved state.
struct StatePiece3D {
    static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_STATE_PIECE3D_TYPE;
    static constexpr std::string_view kTypeName = "haylen.physics3d.StatePiece3D";

    std::span<const std::byte> data{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPhysics3DStatePiece3D toC(const StatePiece3D& value) noexcept {
        HaylenPhysics3DStatePiece3D result{};
        result.header.type = kType;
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
