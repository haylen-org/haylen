// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `70e07ec8c1737369bfc6ffe969814f24f1096c7e7ba31bb2ec28632bbcbc50c4`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"

namespace haylen::platform {
// What the handles of a surface that the GPU device draws into are.
enum class GpuSurfaceKind : std::uint32_t {
    MetalLayer,
    Win32,
    Xlib,
    Wayland,
    Android,
    WebCanvas,
    Gl,
    Port,
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::GpuSurfaceKind> {
    using Value = haylen::platform::GpuSurfaceKind;

    static constexpr std::array<std::pair<std::string_view, Value>, 8> kNames{{{"metalLayer", Value::MetalLayer}, {"win32", Value::Win32}, {"xlib", Value::Xlib}, {"wayland", Value::Wayland}, {"android", Value::Android}, {"webCanvas", Value::WebCanvas}, {"gl", Value::Gl}, {"port", Value::Port}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
