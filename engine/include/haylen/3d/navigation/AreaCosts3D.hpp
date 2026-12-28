// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `9eb9dd1dfa2216b46f5c13c470bd0f45706e6f53d8b20835fb78ea652890805c`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation3D.h"

namespace haylen::navigation3d {

// The cost of walking each of the 64 areas of a mesh and the areas that a search never enters.
struct AreaCosts3D {
    static constexpr std::uint64_t kType = HAYLEN_NAVIGATION3D_AREA_COSTS3D_TYPE;
    static constexpr std::string_view kTypeName = "haylen.navigation3d.AreaCosts3D";

    std::span<const float> costs{};
    std::uint64_t excludedAreas{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenNavigation3DAreaCosts3D toC(const AreaCosts3D& value) noexcept {
        HaylenNavigation3DAreaCosts3D result{};
        result.header.type = kType;
        result.header.next = value.next;
        result.costs = value.costs.data();
        result.costsCount = value.costs.size();
        result.excludedAreas = value.excludedAreas;
        return result;
    }
    [[nodiscard]] static AreaCosts3D fromC(const HaylenNavigation3DAreaCosts3D& value) noexcept {
        AreaCosts3D result;
        result.costs = value.costsCount == 0 ? std::span<const float>() : std::span<const float>(value.costs, value.costsCount);
        result.excludedAreas = value.excludedAreas;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::navigation3d
