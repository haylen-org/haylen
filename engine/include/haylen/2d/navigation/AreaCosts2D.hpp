// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `4ecc9dd3a7c9a6d783af756dd8b77a66faae308aee4dcded88598ab3952c77f3`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation2D.h"

namespace haylen::navigation2d {

// The cost of walking each of the 64 areas of a mesh and the areas that a search never enters.
struct AreaCosts2D {
    std::span<const float> costs{};
    std::uint64_t excludedAreas{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenNavigation2DAreaCosts2D toC(const AreaCosts2D& value) noexcept {
        HaylenNavigation2DAreaCosts2D result{};
        result.header.type = HAYLEN_NAVIGATION2D_AREA_COSTS2D_TYPE;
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
