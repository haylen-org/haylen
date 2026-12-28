// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `22e43b58de890b1f1f7bc730e40186e873a9c9a5df0d5955ac4f7c097d083259`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation2D.h"

namespace haylen::navigation2d {

// The cost of walking each of the 64 areas of a mesh and the areas that a search never enters.
struct AreaCosts2D {
    static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_AREA_COSTS2D_TYPE;
    static constexpr std::string_view kTypeName = "haylen.navigation2d.AreaCosts2D";

    std::span<const float> costs{};
    std::uint64_t excludedAreas{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenNavigation2DAreaCosts2D toC(const AreaCosts2D& value) noexcept {
        HaylenNavigation2DAreaCosts2D result{};
        result.header.type = kType;
        result.header.next = value.next;
        result.costs = value.costs.data();
        result.costsCount = value.costs.size();
        result.excludedAreas = value.excludedAreas;
        return result;
    }
    [[nodiscard]] static AreaCosts2D fromC(const HaylenNavigation2DAreaCosts2D& value) noexcept {
        AreaCosts2D result;
        result.costs = value.costsCount == 0 ? std::span<const float>() : std::span<const float>(value.costs, value.costsCount);
        result.excludedAreas = value.excludedAreas;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::navigation2d
