// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `549004c9aa65aea80abe6ee7990c8214b5ac9f519ffc19cb05b7f5d2e3b16310`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace haylen::platform {

// A rumble of a gamepad or of another device.
struct Rumble {
    static constexpr std::uint64_t kType = HAYLEN_PLATFORM_RUMBLE_TYPE;
    static constexpr std::string_view kTypeName = "haylen.platform.Rumble";

    float low{};
    float high{};
    float duration{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPlatformRumble toC(const Rumble& value) noexcept {
        HaylenPlatformRumble result{};
        result.header.type = kType;
        result.header.next = value.next;
        result.low = value.low;
        result.high = value.high;
        result.duration = value.duration;
        return result;
    }
    [[nodiscard]] static Rumble fromC(const HaylenPlatformRumble& value) noexcept {
        Rumble result;
        result.low = value.low;
        result.high = value.high;
        result.duration = value.duration;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::platform
