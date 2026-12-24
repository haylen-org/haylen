// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `48cd739ee4a34a039f0f5715658f4de4e48137caa188671f4dc1f2f576b5264d`.
#pragma once

#include <cstdint>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation3D.h"

namespace haylen::navigation3d {

// What a backend of 3D navigation offers besides the bake of its meshes, the nearest point and the paths, which every backend has. An app that asks for a capability that its backend does not name gets the error `unsupported`.
struct NavigationCapabilities3D {
    bool files{};
    bool walls{};
    bool randomPoints{};
    bool obstacles{};
    bool links{};
    bool rebuilds{};
    bool triangles{};
    bool crowds{};
    bool debugDrawing{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenNavigation3DNavigationCapabilities3D toC(const NavigationCapabilities3D& value) noexcept {
        HaylenNavigation3DNavigationCapabilities3D result{};
        result.header.type = HAYLEN_NAVIGATION3D_NAVIGATION_CAPABILITIES3D_TYPE;
        result.header.next = value.next;
        result.files = value.files;
        result.walls = value.walls;
        result.randomPoints = value.randomPoints;
        result.obstacles = value.obstacles;
        result.links = value.links;
        result.rebuilds = value.rebuilds;
        result.triangles = value.triangles;
        result.crowds = value.crowds;
        result.debugDrawing = value.debugDrawing;
        return result;
    }
    [[nodiscard]] static NavigationCapabilities3D fromC(const HaylenNavigation3DNavigationCapabilities3D& value) noexcept {
        NavigationCapabilities3D result;
        result.files = value.files;
        result.walls = value.walls;
        result.randomPoints = value.randomPoints;
        result.obstacles = value.obstacles;
        result.links = value.links;
        result.rebuilds = value.rebuilds;
        result.triangles = value.triangles;
        result.crowds = value.crowds;
        result.debugDrawing = value.debugDrawing;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::navigation3d
