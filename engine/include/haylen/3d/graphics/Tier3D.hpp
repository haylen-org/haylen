#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"

namespace haylen::graphics3d {

// The level of the 3D renderer on a device: the portable tier of WebGL2 and OpenGL ES 3.0, and the modern tier of the devices whose buffers serve as storage that shaders read and write, as Metal, Direct3D, Vulkan, OpenGL 4.3, OpenGL ES 3.1 and WebGPU do. A feature that the modern tier draws one way may take another on the portable tier, which its effect reports as a fallback.
enum class Tier3D : std::uint8_t {
    Portable,
    Modern,
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Tier3D> {
    using Value = haylen::graphics3d::Tier3D;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"portable", Value::Portable}, {"modern", Value::Modern}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
