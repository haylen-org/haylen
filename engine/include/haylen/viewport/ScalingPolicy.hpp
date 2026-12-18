// The command "haylen engine contract" generates this file from `engine/contract/viewport.json`, and the digest of the rest of the file is `fddb147cf655c8733d1c417f1f59945989dd8f5cde73f2f83fdabc286cd7eb5c`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"

namespace haylen::viewport {
// How the design space maps onto the framebuffer.
enum class ScalingPolicy : std::uint32_t {
    Fit,
    Fill,
    Stretch,
    Expand,
    PixelPerfect,
    FitWidth,
    None,
};

} // namespace haylen::viewport

namespace haylen::core {

template <> struct EnumNames<haylen::viewport::ScalingPolicy> {
    using Value = haylen::viewport::ScalingPolicy;

    static constexpr std::array<std::pair<std::string_view, Value>, 7> kNames{{{"fit", Value::Fit}, {"fill", Value::Fill}, {"stretch", Value::Stretch}, {"expand", Value::Expand}, {"pixelPerfect", Value::PixelPerfect}, {"fitWidth", Value::FitWidth}, {"none", Value::None}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
