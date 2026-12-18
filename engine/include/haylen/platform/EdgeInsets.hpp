// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c3e8a0bca0031175646ee72177eecdc88a9acfa3d15c677a9b376b526699ccbc`.
#pragma once

#include <cstdint>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace haylen::platform {

// Insets from the edges of the window, in framebuffer pixels.
struct EdgeInsets {
    float left{};
    float top{};
    float right{};
    float bottom{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPlatformEdgeInsets toC(const EdgeInsets& value) noexcept {
        HaylenPlatformEdgeInsets result{};
        result.header.type = HAYLEN_PLATFORM_EDGE_INSETS_TYPE;
        result.header.next = value.next;
        result.left = value.left;
        result.top = value.top;
        result.right = value.right;
        result.bottom = value.bottom;
        return result;
    }
    [[nodiscard]] static EdgeInsets fromC(const HaylenPlatformEdgeInsets& value) noexcept {
        EdgeInsets result;
        result.left = value.left;
        result.top = value.top;
        result.right = value.right;
        result.bottom = value.bottom;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::platform
