// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `6c7c54c7fa572771305de1217db4253dbe47c5c67fc4a2f1645b49ac292fcf4e`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation3D.h"

namespace haylen::navigation3d {

// A volume of the geometry of a bake that marks the walkable cells inside it with an area.
struct AreaVolume3D {
    std::span<const float> outline{};
    float bottom{};
    float top{};
    std::uint32_t area{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenNavigation3DAreaVolume3D toC(const AreaVolume3D& value) noexcept {
        HaylenNavigation3DAreaVolume3D result{};
        result.header.type = HAYLEN_NAVIGATION3D_AREA_VOLUME3D_TYPE;
        result.header.next = value.next;
        result.outline = value.outline.data();
        result.outlineCount = value.outline.size();
        result.bottom = value.bottom;
        result.top = value.top;
        result.area = value.area;
        return result;
    }
    [[nodiscard]] static AreaVolume3D fromC(const HaylenNavigation3DAreaVolume3D& value) noexcept {
        AreaVolume3D result;
        result.outline = value.outlineCount == 0 ? std::span<const float>() : std::span<const float>(value.outline, value.outlineCount);
        result.bottom = value.bottom;
        result.top = value.top;
        result.area = value.area;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::navigation3d
