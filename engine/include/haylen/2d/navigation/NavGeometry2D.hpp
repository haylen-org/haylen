// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `ce0de13e2700f50790cf928a9da8cedef39481d35ca1ffa3ef9afbf2451e8743`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/navigation/Link2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation2D.h"
#include "haylen/core/ContractValues.hpp"

namespace haylen::navigation2d {

// The geometry that a mesh bakes from, which the engine checked: polygons with the area that each paints, in the order they paint, and the links.
struct NavGeometry2D {
    static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_GEOMETRY2D_TYPE;
    static constexpr std::string_view kTypeName = "haylen.navigation2d.NavGeometry2D";

    std::span<const HaylenString> areas{};
    std::span<const float> points{};
    std::span<const uint32_t> polygons{};
    std::span<const uint32_t> polygonAreas{};
    std::span<const HaylenNavigation2DLink2D> links{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenNavigation2DNavGeometry2D toC(const NavGeometry2D& value) noexcept {
        HaylenNavigation2DNavGeometry2D result{};
        result.header.type = kType;
        result.header.next = value.next;
        result.areas = value.areas.data();
        result.areasCount = value.areas.size();
        result.points = value.points.data();
        result.pointsCount = value.points.size();
        result.polygons = value.polygons.data();
        result.polygonsCount = value.polygons.size();
        result.polygonAreas = value.polygonAreas.data();
        result.polygonAreasCount = value.polygonAreas.size();
        result.links = value.links.data();
        result.linksCount = value.links.size();
        return result;
    }
    [[nodiscard]] static NavGeometry2D fromC(const HaylenNavigation2DNavGeometry2D& value) noexcept {
        NavGeometry2D result;
        result.areas = value.areasCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.areas, value.areasCount);
        result.points = value.pointsCount == 0 ? std::span<const float>() : std::span<const float>(value.points, value.pointsCount);
        result.polygons = value.polygonsCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.polygons, value.polygonsCount);
        result.polygonAreas = value.polygonAreasCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.polygonAreas, value.polygonAreasCount);
        result.links = value.linksCount == 0 ? std::span<const HaylenNavigation2DLink2D>() : std::span<const HaylenNavigation2DLink2D>(value.links, value.linksCount);
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::navigation2d
