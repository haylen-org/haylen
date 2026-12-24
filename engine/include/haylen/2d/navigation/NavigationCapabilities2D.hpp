// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `212f9085da8f4a06b41c4835573089e4035ec2a6e1d86a74d0f6bd68fde4f270`.
#pragma once

#include <cstdint>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation2D.h"

namespace haylen::navigation2d {

// What a backend of 2D navigation offers besides the bake of its meshes, the nearest point and the paths, which every backend has. An app that asks for a capability that its backend does not name gets the error `unsupported`.
struct NavigationCapabilities2D {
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

    [[nodiscard]] static HaylenNavigation2DNavigationCapabilities2D toC(const NavigationCapabilities2D& value) noexcept {
        HaylenNavigation2DNavigationCapabilities2D result{};
        result.header.type = HAYLEN_NAVIGATION2D_NAVIGATION_CAPABILITIES2D_TYPE;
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
    [[nodiscard]] static NavigationCapabilities2D fromC(const HaylenNavigation2DNavigationCapabilities2D& value) noexcept {
        NavigationCapabilities2D result;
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

} // namespace haylen::navigation2d
