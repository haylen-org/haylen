#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"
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

    // The names of the roles, which are those of the system colors of CSS.
    static constexpr std::array<std::pair<std::string_view, Role>, kRoleCount> kRoleNames{{
        {"canvas", Role::Canvas},
        {"canvasText", Role::CanvasText},
        {"linkText", Role::LinkText},
        {"grayText", Role::GrayText},
        {"highlight", Role::Highlight},
        {"highlightText", Role::HighlightText},
        {"buttonFace", Role::ButtonFace},
        {"buttonText", Role::ButtonText},
    }};

    [[nodiscard]] static std::optional<Role> roleFromName(std::string_view name) noexcept;
    [[nodiscard]] static std::string_view roleName(Role role) noexcept;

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

template <> struct EnumNames<platform::SystemColors::Role> {
    static std::optional<platform::SystemColors::Role> fromName(std::string_view name) {
        return platform::SystemColors::roleFromName(name);
    }
    static std::string_view name(platform::SystemColors::Role value) {
        return platform::SystemColors::roleName(value);
    }
};

} // namespace haylen::core
