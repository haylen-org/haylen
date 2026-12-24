#pragma once

#include <cstdint>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

class Context;

// What the layout of every GUI of a screen or of a surface depends on besides its nodes and its area: the screen with its safe area and its pixels, and the revision of what every node reads, such as the text scale, the theme and the language.
struct LayoutEnvironment {
    math::Rect2D display;
    math::Rect2D safe;
    math::Vec2 density;
    std::uint64_t revision = 0;

    [[nodiscard]] static LayoutEnvironment read(const Context& context) noexcept;

    friend bool operator==(const LayoutEnvironment&, const LayoutEnvironment&) = default;
};

} // namespace haylen::ui
