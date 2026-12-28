// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `52c06e42ddf32f5faeaf9fab3ed6a05da5b397a40fa8bd3747df3a25703ed0cb`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation3D.h"

namespace haylen::navigation3d {

// What a backend of 3D navigation offers besides the bake of its meshes, the nearest point and the paths, which every backend has. An app that asks for a capability that its backend does not name gets the error `unsupported`.
struct NavigationCapabilities3D {
    static constexpr std::uint64_t kType = HAYLEN_NAVIGATION3D_NAVIGATION_CAPABILITIES3D_TYPE;
    static constexpr std::string_view kTypeName = "haylen.navigation3d.NavigationCapabilities3D";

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
        result.header.type = kType;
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
