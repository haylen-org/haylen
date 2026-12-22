// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `80a74f83218f680228e935a0309047c1e87cd222629ae400dbece42eef17f0d7`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/navigation/Link3D.hpp"
#include "haylen/3d/navigation/Volume3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation3D.h"
#include "haylen/core/ContractValues.hpp"

namespace haylen::navigation3d {

// The geometry that a mesh bakes from, which the engine checked: triangles with the area of each, the volumes that mark areas and the links.
struct Geometry3D {
    std::span<const HaylenString> areas{};
    std::span<const float> vertices{};
    std::span<const uint32_t> triangles{};
    std::span<const uint32_t> triangleAreas{};
    std::span<const HaylenNavigation3DVolume3D> volumes{};
    std::span<const HaylenNavigation3DLink3D> links{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenNavigation3DGeometry3D toC(const Geometry3D& value) noexcept {
        HaylenNavigation3DGeometry3D result{};
        result.header.type = HAYLEN_NAVIGATION3D_GEOMETRY3D_TYPE;
        result.header.next = value.next;
        result.areas = value.areas.data();
        result.areasCount = value.areas.size();
        result.vertices = value.vertices.data();
        result.verticesCount = value.vertices.size();
        result.triangles = value.triangles.data();
        result.trianglesCount = value.triangles.size();
        result.triangleAreas = value.triangleAreas.data();
        result.triangleAreasCount = value.triangleAreas.size();
        result.volumes = value.volumes.data();
        result.volumesCount = value.volumes.size();
        result.links = value.links.data();
        result.linksCount = value.links.size();
        return result;
    }
    [[nodiscard]] static Geometry3D fromC(const HaylenNavigation3DGeometry3D& value) noexcept {
        Geometry3D result;
        result.areas = value.areasCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.areas, value.areasCount);
        result.vertices = value.verticesCount == 0 ? std::span<const float>() : std::span<const float>(value.vertices, value.verticesCount);
        result.triangles = value.trianglesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.triangles, value.trianglesCount);
        result.triangleAreas = value.triangleAreasCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.triangleAreas, value.triangleAreasCount);
        result.volumes = value.volumesCount == 0 ? std::span<const HaylenNavigation3DVolume3D>() : std::span<const HaylenNavigation3DVolume3D>(value.volumes, value.volumesCount);
        result.links = value.linksCount == 0 ? std::span<const HaylenNavigation3DLink3D>() : std::span<const HaylenNavigation3DLink3D>(value.links, value.linksCount);
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::navigation3d
