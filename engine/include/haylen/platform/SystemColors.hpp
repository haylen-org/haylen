#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::platform {

// The colors that the system forces on every app while forced colors are on, such as a contrast theme of Windows or the forced colors of a browser: the eight colors that those themes let the person choose.
class SystemColors final {
  public:
    enum class Role : std::uint8_t {
        Canvas,
        CanvasText,
        LinkText,
        GrayText,
        Highlight,
        HighlightText,
        ButtonFace,
        ButtonText,
    };

    static constexpr std::size_t kRoleCount = 8;

    [[nodiscard]] math::Color get(Role role) const noexcept {
        return colors[static_cast<std::size_t>(role)];
    }
    void set(Role role, math::Color value) noexcept {
        colors[static_cast<std::size_t>(role)] = value;
    }

    friend bool operator==(const SystemColors&, const SystemColors&) = default;

  private:
    std::array<math::Color, kRoleCount> colors{};
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::SystemColors::Role> : EnumTable<haylen::platform::SystemColors::Role> {
    static constexpr std::array<Entry, 8> kNames{{
        {"canvas", Value::Canvas},
        {"canvasText", Value::CanvasText},
        {"linkText", Value::LinkText},
        {"grayText", Value::GrayText},
        {"highlight", Value::Highlight},
        {"highlightText", Value::HighlightText},
        {"buttonFace", Value::ButtonFace},
        {"buttonText", Value::ButtonText},
    }};
};

} // namespace haylen::core
