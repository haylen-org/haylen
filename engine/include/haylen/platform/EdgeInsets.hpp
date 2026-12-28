// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `d5809b043d9f29d6d56a6463398b55dde604b93018cf90e5feedaef7f14f3c19`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace haylen::platform {

// Insets from the edges of the window, in framebuffer pixels.
struct EdgeInsets {
    static constexpr std::uint64_t kType = HAYLEN_PLATFORM_EDGE_INSETS_TYPE;
    static constexpr std::string_view kTypeName = "haylen.platform.EdgeInsets";

    float left{};
    float top{};
    float right{};
    float bottom{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPlatformEdgeInsets toC(const EdgeInsets& value) noexcept {
        HaylenPlatformEdgeInsets result{};
        result.header.type = kType;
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
