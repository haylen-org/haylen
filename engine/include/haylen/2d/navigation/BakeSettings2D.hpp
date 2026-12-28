// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `a307948e58b6bd4d4ca220ea17babdbe1374da3ef81528067c6d93bcf207c8f5`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation2D.h"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::navigation2d {

// How a mesh bakes, which the engine checked, in the units of the world.
struct BakeSettings2D {
    static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_BAKE_SETTINGS2D_TYPE;
    static constexpr std::string_view kTypeName = "haylen.navigation2d.BakeSettings2D";

    float tileSize{};
    std::uint32_t maxObstacles{};
    bool hasBounds{};
    haylen::math::Rect2D bounds{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenNavigation2DBakeSettings2D toC(const BakeSettings2D& value) noexcept {
        HaylenNavigation2DBakeSettings2D result{};
        result.header.type = kType;
        result.header.next = value.next;
        result.tileSize = value.tileSize;
        result.maxObstacles = value.maxObstacles;
        result.hasBounds = value.hasBounds;
        result.bounds = haylen::core::ContractValues::toC(value.bounds);
        return result;
    }
    [[nodiscard]] static BakeSettings2D fromC(const HaylenNavigation2DBakeSettings2D& value) noexcept {
        BakeSettings2D result;
        result.tileSize = value.tileSize;
        result.maxObstacles = value.maxObstacles;
        result.hasBounds = value.hasBounds;
        result.bounds = haylen::core::ContractValues::fromC(value.bounds);
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::navigation2d
