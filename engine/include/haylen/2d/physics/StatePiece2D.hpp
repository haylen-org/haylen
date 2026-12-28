// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `015797d0ef94d551a6814d7eb4dbadbaed7b73de1bda5fa5b2540b1645402e41`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractValues.hpp"

namespace haylen::physics2d {

// A piece of a saved state.
struct StatePiece2D {
    static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_STATE_PIECE2D_TYPE;
    static constexpr std::string_view kTypeName = "haylen.physics2d.StatePiece2D";

    std::span<const std::byte> data{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPhysics2DStatePiece2D toC(const StatePiece2D& value) noexcept {
        HaylenPhysics2DStatePiece2D result{};
        result.header.type = kType;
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
